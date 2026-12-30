// The vehicles' physics (PS2 C_Vehicle_kernel.cpp; the PC's file is most likely the one at 0x4df9a0-0x4eac6c,
// docs/game-files.md, whose functions are PS2's from Tick to BodyCollision, in PS2's order). The wheels are
// S_wheel's, the engine's curve and clutch are the vehicle's own members.

// Move sums the wheel contact normal at 0x4e4777 and the collision displacement at 0x4e5ed3 in Z, Y, X order.
#define GAME_S_VECTOR_NORMALIZE_CORNER
#define GAME_S_VECTOR_COLLISION_ZYX
#define GAME_S_VECTOR_LENGTH_XZY
#define GAME_S_VECTOR_MAGNITUDE_STEPWISE
#define GAME_S_VECTOR_NORMALIZE_TANGENT
#define GAME_S_VECTOR_NORMALIZE_STEPWISE
#define GAME_S_VECTOR_NORMALIZE_WHEEL
#define GAME_S_VECTOR_DOT_ODOMETER
#include "vehicles/C_Vehicle.h"
#include "vc6_inlining.h"

#include <math.h>
#include <stdlib.h>

// BodyCollision's two scratch vectors, whose original addresses are the function-local statics' 16-byte objects
// (allocator byte at +0, _First/_Last/_End at +4/+8/+0xc). Written here at file scope as the original addresses'
// names: the function-scope marker form cannot pair the object, because BodyCollision is a line function with no
// symbol for match_static_variables, so the original's +4/+8/+0xc operands stay unnamed. Pairing the object by name
// lets reccmp resolve them from the recompiled 16-byte PDB type; the declarations themselves stay in the function.
// GLOBAL: GAME 0x63d9fc
// sorted_heads

// GLOBAL: GAME 0x63d9ec
// sorted_emitors

// FUNCTION: GAME 0x4df9a0
void C_Vehicle::Tick(uint time)
{
    float force_f;
    float dt;
    float force_r;
    int i;
    bool can_shift;
    int j;

    if (time == 0)
        time = 1;
    if (motor_cut)
    {
        motor_cut_engine_on = engine_on;
        engine_on = false;
        power_forward = 0.0f;
        power_reverse = 0.0f;
    }
    if (lock_count > 0)
        vehicle_flags |= VEHF_LOCKED;
    else
        vehicle_flags &= ~VEHF_LOCKED;
    if (velocity_angle > PI / 2 && gear > 0 && power_forward > 0.0f &&
        (gear_flags & (GEARF_SLIPPING | GEARF_CLUTCH_ON)) && speed > 1.0f)
    {
        brake_value = 1.0f;
        vehicle_flags |= VEHF_AUTO_BRAKE;
    }
    vehicle_flags &= ~VEHF_AT_REST;
    if (wake_request)
    {
        vehicle_flags |= VEHF_AWAKE;
        rest_timer = 0;
        still_timer = 0;
    }
    dt = (float)time * 0.001f;
    if (control_mode == VEHCONTROL_FIXED_STEERING)
        UpdateSteeringWheels(dt);
    if (engine_on && tank_fuel > 0.0001f)
    {
        float fuel_use = rotations / max_rotations * 0.2f;
        fuel_use += (float)(control_mode == VEHCONTROL_TRACKS ? (fabs(power_reverse_applied) + fabs(power_forward_applied)) * 0.5 :
                            fabs(power_forward_applied)) *
                0.8f;
        tank_fuel -= fuel_use * fuel_use_rate * dt;
        if (tank_fuel < 0.0001f)
        {
            tank_fuel = 0.0f;
            engine_stalled = true;
            power_forward = 0.0f;
            power_reverse = 0.0f;
        }
    }
    else if (engine_on)
    {
        tank_fuel = 0.0f;
        engine_stalled = true;
        power_forward = 0.0f;
        power_reverse = 0.0f;
    }
    if (engine_on)
    {
        if (sounds_enabled)
            EngineFreq(dt);
    }
    else if (motor_cut)
        MotorSoundOff();
    else if (engine_starting)
        EngineSnd(true);
    if (detail_flags & VEHDETAIL_PLAYER)
    {
        if (handbrake_value > 0.0f)
        {
            if (sounds_enabled)
                HandBrake();
        }
        else
            handbrake_snd_played = false;
    }
    float throttle = power_forward;
    power_forward_applied = throttle;
    power_reverse_applied = power_reverse;
    if (analog_clutch)
        clutch_smoothed = clutch_value;
    else if (clutch_smoothed > clutch_value)
    {
        clutch_smoothed -= dt * clutch_disengage_rate;
        if (clutch_smoothed < clutch_value)
            clutch_smoothed = clutch_value;
    }
    else if (clutch_smoothed < clutch_value)
    {
        clutch_smoothed += dt * clutch_disengage_rate;
        if (clutch_smoothed > clutch_value)
            clutch_smoothed = clutch_value;
    }
    float rotations_diff = rotations - speed / drive_wheel_circumference * gear_ratios[gear];
    can_shift = true;
    if (fabs(rotations_diff) > 3.0 && rotations_diff > 0.0f)
        can_shift = false;
    if (gear != 0 && can_shift)
    {
        for (j = 0; j < num_wheels; j++)
        {
            if ((wheels[j]->flags & (WHEELF_DRIVE | WHEELF_STRIP)) && (wheels[j]->flags & WHEELF_SPINNING))
            {
                can_shift = false;
                break;
            }
        }
    }
    i = gear + 1;
    if ((((detail_flags & VEHDETAIL_DAMAGE) && gearbox_energy > 0.0f) || !(detail_flags & VEHDETAIL_DAMAGE)) &&
        engine_on && auto_gearing && has_driver && !(vehicle_flags & VEHF_AUTO_BRAKE) &&
        (clutch_engagement > 0.9f || (gear_flags & GEARF_IDLE)) && gear != 0 &&
        (drive_wheel_grounded || has_strips) && !(gear_flags & ~(GEARF_IDLE | GEARF_CLUTCH_ON)))
    {
        if (gear > 0)
        {
            if (velocity_angle > PI / 2 && throttle < 0.3f && !(vehicle_flags & VEHF_GEAR_HOLD) &&
                (control_mode == VEHCONTROL_NORMAL || control_mode == VEHCONTROL_FIXED_STEERING) &&
                speed > 1.0f)
            {
                gear = -1;
                wanted_gear = -1;
                i = 0;
            }
            else if (rotations > upshift_rotations[i - 1] && gear < num_gears && can_shift)
            {
                if (model_dir.y > 0.0f)
                {
                    S_vector v = model_dir;
                    v.y = 0.0f;
                    float slope_force = sin(model_dir.AngleTo(v)) * mass * gravity;
                    float moment;
                    _GetMaxMomentByRot(downshift_rotations[i] * 60.0f, &moment, gear + 1, false);
                    moment = moment / drive_wheel_radius;
                    if (moment > slope_force)
                        SetGear(gear + 1);
                }
                else
                    SetGear(i);
            }
            else if (rotations < downshift_rotations[i - 1] && gear > 1 && brake_value < 0.3f)
            {
                j = 2;
                if (i > 2)
                {
                    float ratio = 1.0f / gear_ratios[i - 1];
                    do
                    {
                        if ((ratio * gear_ratios[j - 1]) * rotations >= downshift_rotations[j - 1] &&
                            (ratio * gear_ratios[j - 1]) * rotations < upshift_rotations[j - 1])
                            break;
                        j++;
                    } while (j < i);
                }
                SetGear(j - 1);
            }
            else if (gear > 1 && upshift_rotations[gear - 1] -
                     (upshift_rotations[gear - 1] - downshift_rotations[gear - 1]) * 0.25f > rotations &&
                     throttle > 0.3f && prev_power_forward < 0.3f &&
                     (control_mode == VEHCONTROL_NORMAL || control_mode == VEHCONTROL_FIXED_STEERING))
                SetGear(gear - 1);
            else if (min_rotations + 0.01f >= rotations &&
                     (control_mode == VEHCONTROL_NORMAL || control_mode == VEHCONTROL_FIXED_STEERING) &&
                     brake_value > 0.3f && speed < 1.0f)
            {
                reverse_timer += dt;
                if (reverse_timer > 0.002f)
                    SetGear(-1);
            }
        }
        else if (gear < 0)
        {
            if (velocity_angle < PI / 2 && throttle < 0.3f && !(vehicle_flags & (VEHF_AT_REST | VEHF_GEAR_HOLD)) &&
                speed > 1.0f)
            {
                gear = 1;
                wanted_gear = 1;
                i = 2;
            }
            else if (brake_value > 0.3f && min_rotations + 0.01f >= rotations && speed < 1.0f)
            {
                reverse_timer += dt;
                if (reverse_timer > 0.002f)
                    SetGear(1);
            }
        }
    }
    prev_power_forward = power_forward_applied;
    vehicle_flags &= ~VEHF_AUTO_BRAKE;
    prev_power_reverse = power_reverse_applied;
    if (control_mode == VEHCONTROL_NORMAL || control_mode == VEHCONTROL_FIXED_STEERING)
    {
        force_f = MotorForce(dt, power_forward_applied) * 0.5f;
        force_r = force_f;
        if (auto_gearing && (gear_flags & (GEARF_ENGAGING | GEARF_DISENGAGING)) && !(gear_flags & GEARF_SLIPPING))
        {
            float twice = force_f * 2;
            float limit = gear_ratios[gear] * clutch_engagement * clutch_moment * power_boost;
            if ((twice > limit && !(gear_flags & GEARF_ENGAGING)) || twice * 0.8f > limit)
            {
                // Keep the rear force in the FPU through both multiplications (0x4e02bf).
                float factor = limit / twice;
                force_f *= factor;
                force_r *= factor;
            }
        }
    }
    else if (control_mode == VEHCONTROL_TRACKS)
    {
        force_f = MotorForce(dt, fabs(power_forward_applied)) * 0.5f;
        if (power_forward_applied < 0.0f)
            force_f = -force_f;
        force_r = MotorForce(dt, fabs(power_reverse_applied)) * 0.5f;
        if (power_reverse_applied < 0.0f)
            force_r = -force_r;
    }
    force_f *= power_boost;
    force_r *= power_boost;
    if (!(vehicle_flags & VEHF_AWAKE) || (vehicle_flags & VEHF_LOCKED))
    {
        if (!((power_forward > idle_throttle || power_reverse > idle_throttle) && gear != 0 || gear == 0 || wheelspin))
        {
            prev_rotations = rotations;
            MotorRot(dt, force_r + force_f);
            if (rotations <= min_rotations)
            {
                gear_flags &= ~GEARF_ENGAGING;
                clutch_engagement = 0.0f;
                gear_flags |= GEARF_IDLE;
                if (engine_on && speed < 0.7f)
                {
                    brake_value = 1.0f;
                    vehicle_flags |= VEHF_AUTO_BRAKE;
                }
            }
            else
            {
                gear_flags &= ~GEARF_IDLE;
                vehicle_flags |= VEHF_AWAKE;
            }
            if (!has_driver && !(vehicle_flags & VEHF_AWAKE))
            {
                rest_timer += time;
                if (rest_timer > 1000)
                {
                    vehicle_flags &= ~VEHF_AWAKE;
                    vehicle_flags |= VEHF_AT_REST;
                }
            }
            return;
        }
        vehicle_flags |= VEHF_AWAKE;
    }
    if ((control_mode == VEHCONTROL_NORMAL || control_mode == VEHCONTROL_FIXED_STEERING) &&
        (gear_flags & GEARF_CLUTCH_ON))
    {
        if (gear != 0)
        {
            float drive_rotations = speed / drive_wheel_circumference * gear_ratios[gear];
            gear_flags &= ~GEARF_IDLE;
            if (rotations <= min_rotations)
            {
                gear_flags &= ~GEARF_ENGAGING;
                clutch_engagement = 0.0f;
                if (power_forward_applied > idle_throttle)
                {
                    if (auto_gearing && !(gear_flags & (GEARF_ENGAGING | GEARF_DISENGAGING)) &&
                        drive_rotations < downshift_rotations[gear] && gear > 1)
                    {
                        j = gear;
                        do
                        {
                            if (1.0f / gear_ratios[gear] * gear_ratios[j - 1] * drive_rotations >=
                                    downshift_rotations[j - 1] &&
                                rotations / gear_ratios[i - 1] * gear_ratios[j - 1] < upshift_rotations[j - 1])
                                break;
                            j--;
                        } while (j > 1);
                        SetGear(j);
                    }
                    gear_flags |= GEARF_SLIPPING;
                }
                else
                {
                    gear_flags &= ~GEARF_SLIPPING;
                    if (speed < 0.7f && engine_on)
                    {
                        brake_value = 1.0f;
                        vehicle_flags |= VEHF_AUTO_BRAKE;
                    }
                }
                gear_flags |= GEARF_IDLE;
            }
            else if (power_forward_applied <= idle_throttle)
            {
                if (!(gear_flags & (GEARF_ENGAGING | GEARF_DISENGAGING)))
                    clutch_engagement = clutch_smoothed;
                gear_flags &= ~GEARF_SLIPPING;
            }
            else if (clutch_slip_rotations + 0.1f > rotations)
                gear_flags |= GEARF_SLIPPING;
            if (power_forward_applied > idle_throttle &&
                (gear == -1 || gear == 1 || (gear > 1 && !auto_gearing)))
            {
                if (gear_flags & GEARF_SLIPPING)
                {
                    if (drive_rotations < clutch_full_rotations)
                    {
                        gear_flags &= ~GEARF_ENGAGING;
                        if (rotations < clutch_full_rotations && slip_engagement < 0.0f)
                        {
                            clutch_engagement = (force_r + force_f) / (gear_ratios[gear] * clutch_moment * power_boost * 2);
                        }
                        else
                        {
                            if (rotations > peak_end_rotations)
                            {
                                gear_flags &= ~(GEARF_SLIPPING | GEARF_SLIP_HOLD);
                                clutch_engagement = 1.0f;
                            }
                            else
                            {
                                if (slip_engagement < 0.0f)
                                {
                                    clutch_engagement = (force_r + force_f) / (gear_ratios[gear] * clutch_moment * power_boost);
                                    if (clutch_engagement > 1.0f)
                                        clutch_engagement = 1.0f;
                                    slip_engagement = clutch_engagement;
                                }
                                else if (gear_flags & GEARF_SLIP_HOLD)
                                    clutch_engagement = slip_engagement;
                                else if (prev_speed > speed)
                                {
                                    gear_flags |= GEARF_SLIP_HOLD;
                                    slip_engagement = -1.0f;
                                }
                                else if (drive_rotations > clutch_bite_rotations)
                                    clutch_engagement = (1.0f - (clutch_full_rotations - drive_rotations) /
                                            (clutch_full_rotations - clutch_bite_rotations)) *
                                                      (1.0f - slip_engagement) +
                                                  slip_engagement;
                                else
                                    clutch_engagement = slip_engagement;
                                if (force_r + force_f < 0.0f)
                                {
                                    slip_engagement = -1.0f;
                                    gear_flags &= ~(GEARF_SLIPPING | GEARF_SLIP_HOLD);
                                    clutch_engagement = 1.0f;
                                }
                            }
                        }
                        if (clutch_smoothed < clutch_engagement)
                        {
                            slip_engagement = -1.0f;
                            clutch_engagement = clutch_smoothed;
                            gear_flags &= ~(GEARF_SLIPPING | GEARF_SLIP_HOLD);
                        }
                    }
                    else
                    {
                        gear_flags &= ~(GEARF_SLIPPING | GEARF_SLIP_HOLD);
                        slip_engagement = -1.0f;
                        gear_flags |= GEARF_ENGAGING;
                    }
                }
                else if (rotations < clutch_slip_rotations)
                    gear_flags |= GEARF_SLIPPING;
                else if (!(gear_flags & (GEARF_SLIPPING | GEARF_IDLE)))
                    gear_flags |= GEARF_ENGAGING;
            }
            else
            {
                if (gear > 1)
                    gear_flags &= ~GEARF_SLIPPING;
                slip_engagement = -1.0f;
                gear_flags &= ~GEARF_SLIP_HOLD;
                if (!(gear_flags & (GEARF_SLIPPING | GEARF_IDLE)))
                    gear_flags |= GEARF_ENGAGING;
            }
        }
        else if (gear_flags & GEARF_SLIPPING)
        {
            gear_flags &= ~(GEARF_SLIPPING | GEARF_SLIP_HOLD);
            slip_engagement = -1.0f;
            gear_flags |= GEARF_ENGAGING;
        }
    }
    prev_rotations = rotations;
    prev_speed = speed;
    prev_roll_speed = roll_speed;
    if (!(vehicle_flags & VEHF_LOCKED))
        Engine(dt, force_f, force_r);
    if (engine_stalled)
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
                if (wheels[j]->flags & WHEELF_SKIDDING)
                {
                    found = true;
                    break;
                }
            }
            if (!found)
                vehicle_flags &= ~VEHF_UNSTABLE;
        }
    }
    S_vector diff = model_pos - still_pos;
    if (diff.Magnitude2() < 0.0225f)
        still_timer += time;
    else
    {
        still_timer = 0;
        still_pos = model_pos;
    }
    rest_timer += time;
    if (!(vehicle_flags & VEHF_AT_REST))
    {
        rest_timer = 0;
        return;
    }
    if (rest_timer > 1000 || still_timer > 4000)
        vehicle_flags &= ~VEHF_AWAKE;
}

// The vehicle's update after the physics step: the sounds, the wheels' vibration, the doors, windows, lights and
// moving parts, and the collisions' places. The result is what C_car::Update acts on: 2 makes the car inactive,
// 0 takes it away
// FUNCTION: GAME 0x4e0a70
int C_Vehicle::Update(uint time)
{
    int i;
    if (motor_cut)
        engine_on = motor_cut_engine_on;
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
        puncture_timer += time;
        for (i = num_wheels; i--; ) {
            uint flags = wheels[i]->flags;
            if ((flags & WHEELF_PUNCTURED) && (flags & WHEELF_COLLISION) &&
                !(flags & (WHEELF_DROPPED_OUT | WHEELF_LOCKED))) {
                puncture_timer = 0;
                break;
            }
        }
        if (puncture_timer < 1000)
            CrashTyreSnd(true);
        else {
            CrashTyreSnd(false);
            puncture_timer = 1000;
        }
    }
    lightness_timer += time;
    if (lightness_timer > 300 && model_rendered) {
        lightness_timer = 0;
        lightness = scene->GetLightness(world_pos, NULL, 0, NULL);
    }
    if (num_wheels > 0)
        odometer += velocity_dir.DotOdometer(wheels[0]->roll_dir) * step_distance;
    DoDoors(dt);
    DoWindows(dt);
    if (detail_flags & VEHDETAIL_SLAIF) {
        for (i = num_wheels; i--; ) {
            if (wheels[i]->flags & WHEELF_SKIDDING)
                Slaif(i);
            else
                SlaifEnd(i);
        }
    }
    if (vehicle_flags & VEHF_AWAKE) {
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
        if (upper_coll_on) {
            ((I3D_bsphere &)upper_coll.bsphere).pos = model_pos;
            gifCollision.DynUpdate(&upper_coll);
        }
        for (i = num_wheels; i--; ) {
            S_wheel *w = wheels[i];
            if (!(w->flags & WHEELF_DROPPED_OUT)) {
                if (bump_factor != 0.0f) {
                    float limit = w->bump.y;
                    limit += w->bump.x;
                    if (own_bumps) {
                        if (w->bump_distance > limit) {
                            w->bump.z = 0.0f;
                            if (limit > 0.0f) {
                                if ((float)(w->bump_distance - floor(w->bump_distance / limit) * limit) >= w->bump.x)
                                    w->bump.z = w->bump_height;
                            }
                            w->bump_distance = 0.0f;
                            w->bump.x = ((rand() % 100) * 0.01f) * (w->bump_flat_max - w->bump_flat_min) +
                                    w->bump_flat_min;
                            w->bump.y = ((rand() % 100) * 0.01f) * (w->bump_len_max - w->bump_len_min) +
                                    w->bump_len_min;
                            w->bump_height = ((rand() % 200 - 100) * 0.01f) * w->bump_height_max;
                            float half = w->bump_height_max * 0.5f;
                            if (fabs(w->bump_height) < half) {
                                if (w->bump_height > 0.0f)
                                    w->bump_height = half;
                                else
                                    w->bump_height = -half;
                            }
                        }
                        else if (w->bump_distance >= w->bump.x)
                            w->bump.z = w->bump_height;
                    }
                    else {
                        if (w->bump_distance > limit) {
                            w->bump.z = 0.0f;
                            if (limit > 0.0f) {
                                if ((float)(w->bump_distance - floor(w->bump_distance / limit) * limit) >= w->bump.x)
                                    w->bump.z = w->bump_height;
                            }
                            w->bump_distance = 0.0f;
                            w->bump.x = v_materials[s_material_conv_tbl[w->material]].bump_flat_min +
                                    (v_materials[s_material_conv_tbl[w->material]].bump_flat_max -
                                     v_materials[s_material_conv_tbl[w->material]].bump_flat_min) *
                                    ((rand() % 100) * 0.01f);
                            w->bump.y = v_materials[s_material_conv_tbl[w->material]].bump_len_min +
                                    (v_materials[s_material_conv_tbl[w->material]].bump_len_max -
                                     v_materials[s_material_conv_tbl[w->material]].bump_len_min) *
                                    ((rand() % 100) * 0.01f);
                            w->bump_height = ((rand() % 200 - 100) * 0.01f) *
                                    v_materials.begin()[s_material_conv_tbl[w->material]].bump_height_max;
                            float half = v_materials[s_material_conv_tbl[w->material]].bump_height_max * 0.5f;
                            if (fabs(w->bump_height) < half) {
                                if (w->bump_height > 0.0f)
                                    w->bump_height = half;
                                else
                                    w->bump_height = -half;
                            }
                        }
                        else if (w->bump_distance >= w->bump.x)
                            w->bump.z = w->bump_height;
                    }
                }
            }
            else
                detail_flags |= VEHDETAIL_BODY_COLLS;
        }
    }
    if (control_mode == VEHCONTROL_NORMAL)
        UpdateSteeringWheels(dt);
    else if (control_mode == VEHCONTROL_FIXED_STEERING) {
        for (i = num_wheels; i--; ) {
            S_wheel *w = wheels[i];
            if (w->flags & WHEELF_STEERED) {
                S_quat q;
                q.Make(S_vector(0.0f, 1.0f, 0.0f), 0.0f);
                wheels[i]->parent->SetRot(q);
            }
        }
    }
    DoLights(dt);
    if (detail_flags & VEHDETAIL_ROTATION_WHEELS)
        UpdateRotationWheels(dt);
    if (model_rendered) {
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
    wheelspin = false;
    if (damage_flags & VEHDAMAGEF_PARTS) {
        for (i = deform_zones.size(); i--; )
            deform_zones[i].flags &= ~DEFZONEF_DAMAGED;
        for (i = num_wheels; i--; ) {
            S_wheel *w = wheels[i];
            if (w->flags & WHEELF_DAMAGED) {
                if (w->energy < w->bend_energy)
                    w->bend_angle = (1.0f - w->energy / w->bend_energy) * w->bend_angle_max;
            }
            wheels[i]->flags &= ~WHEELF_DAMAGED;
        }
        damage_flags &= ~VEHDAMAGEF_PARTS;
    }
    damage_flags &= ~(VEHDAMAGEF_MOTOR | VEHDAMAGEF_GEARBOX);
    for (i = seats.size(); i--; ) {
        S_DOOR *d = seats[i].door;
        if (d && (d->flags & DOORF_MOVING)) {
            idle = false;
            break;
        }
    }
    model_sector = model_frame->GetParent();
    if (idle && (lights & (VLIGHT_LIGHT | VLIGHT_INDICATOR_L | VLIGHT_INDICATOR_R)))
        idle = false;
    old_detail_flags = detail_flags;
    if (on_bridge) {
        rest_timer = 0;
        still_timer = 0;
        vehicle_flags |= VEHF_AWAKE | VEHF_ON_BRIDGE;
    }
    else
        vehicle_flags &= ~VEHF_ON_BRIDGE;
    bool skip_gear = false;
    if (!(vehicle_flags & VEHF_AWAKE) && idle && !has_driver && !engine_on) {
        if (!wake_request)
            return 2;
    }
    else if (!wake_request) {
        if (!(brake_value > 0.9f && power_forward_applied > 0.0f))
            skip_gear = true;
    }
    if (!skip_gear && (((detail_flags & VEHDETAIL_DAMAGE) && gearbox_energy > 0.0f) ||
            !(detail_flags & VEHDETAIL_DAMAGE))) {
        if (engine_on && auto_gearing && gear && (drive_wheel_grounded || has_strips) && wanted_gear > 0) {
            float r = speed / drive_wheel_circumference * gear_ratios[gear];
            if (num_gears > 1 && r < downshift_rotations[2])
                SetGear(1);
            else if (num_gears > 2 && r < downshift_rotations[3])
                SetGear(2);
        }
    }
    wake_request = false;
    on_bridge = false;
    steer_to_point = false;
    return 1;
}

// PS2 name: the engine's force, the throttle's step first. Returns the engine's moment while it runs
// FUNCTION: GAME 0x4e15b0
float C_Vehicle::MotorForce(float dt, float throttle)
{
    int g = gear + 1;
    if (throttle < idle_throttle)
        throttle = idle_throttle;
    vehicle_flags &= ~VEHF_GEAR_HOLD;
    float moment;
    if (engine_on) {
        moment = ComputeMoment(rotations, throttle * motor_power_factor);
        float t = 0.0f;
        if (moment > load_moment_min) { // the inner test repeats the outer one (the original's code)
            if (moment > load_moment_min)
                t = 1.0f;
            else
                t = (moment - load_moment_min) / (load_moment_max - load_moment_min);
        }
        // Repeat the products on assignment so VC6 reloads each rounded step after the comparison.
        float step = dt * load_rise_rate;
        if (t > engine_load + step)
            engine_load += dt * load_rise_rate;
        else {
            step = dt * load_fall_rate;
            if (t < engine_load - step)
                engine_load -= dt * load_fall_rate;
            else
                engine_load = t;
        }
        if (engine_load > 1.0f)
            engine_load = 1.0f;
        else if (engine_load < 0.0f)
            engine_load = 0.0f;
        moment *= gear_ratios[g - 1];
        if (speed > speed_limit)
            moment = -1.0f;
        if (rotations > max_rotations)
            moment = -1.0f;
        if (moment <= 0.0f) {
            if (clutch_engagement > 0.9f && gear && speed < 0.5f)
                vehicle_flags |= VEHF_GEAR_HOLD;
        }
    } else {
        moment = 0.0f;
        float z = velocity.z;
        float y = velocity.y;
        float x = velocity.x;
        float sq = x * x + y * y + z * z;
        if (IsMrgZeroLess(sq) || (!(fabs(sq - 1.0f) < MRG_ZERO) && (float)sqrt(sq) < 0.5f)) {
            if (gear != 0)
                vehicle_flags |= VEHF_GEAR_HOLD;
        }
    }
    return moment;
}

// The moment the engine gives at rot revolutions and the throttle (PS2 ComputeMoment: a curve through the points
// 0x474 to 0x480 at the revolutions 0x5ec, 0x484, 0x488, 0x48c and the highest, plus a braking part)
// FUNCTION: GAME 0x4e1830
float C_Vehicle::ComputeMoment(float rot, float throttle)
{
    float r = rot;
    if (r < min_rotations)
        r = min_rotations;
    float moment;
    if (r <= peak_start_rotations) {
        if (moment_peak >= moment_at_idle)
            moment = (moment_peak - moment_at_idle) * ((r - min_rotations) / (peak_start_rotations - min_rotations)) + moment_at_idle;
        else
            moment = moment_at_idle - (moment_at_idle - moment_peak) * ((r - min_rotations) / (peak_start_rotations - min_rotations));
    }
    else if (r > peak_start_rotations && r <= peak_end_rotations)
        moment = moment_peak;
    else if (r > peak_end_rotations && r <= power_rotations) {
        if (moment_at_power >= moment_peak)
            moment = (moment_at_power - moment_peak) * ((r - peak_end_rotations) / (power_rotations - peak_end_rotations)) + moment_peak;
        else
            moment = moment_peak - (moment_peak - moment_at_power) * ((r - peak_end_rotations) / (power_rotations - peak_end_rotations));
    }
    else {
        if (moment_at_max >= moment_at_power)
            moment = (moment_at_max - moment_at_power) * ((r - power_rotations) / (max_rotations - power_rotations)) + moment_at_power;
        else
            moment = moment_at_power - (moment_at_power - moment_at_max) * ((r - power_rotations) / (max_rotations - power_rotations));
    }
    float braking = rot / max_rotations * engine_braking;
    float result = (moment + braking) * throttle - braking;
    return result;
}

// PS2 name (PS2's takes three floats): the engine's revolutions follow the wheels' through the clutch, and the
// clutch moves to the wanted gear and back
// FUNCTION: GAME 0x4e19d0
void C_Vehicle::MotorRot(float dt, float moment)
{
    // GLOBAL: GAME 0x634cd4
    static bool rot_above;
    float max_change = clutch_moment * power_boost * clutch_engagement;
    float inv = 1.0f / gear_ratios[gear];
    float change = inv * wheel_grip_moment;
    float target = (gear_ratios[gear] * speed) / drive_wheel_circumference;
    float w = inv * moment;
    if (change > max_change)
        change = max_change;
    bool within = false;
    if (change > fabs(w))
        within = true;
    bool changed = false;
    bool follow = false;
    if (control_mode == VEHCONTROL_NORMAL || control_mode == VEHCONTROL_FIXED_STEERING) {
        if ((velocity_angle > PI / 2 && gear > 0) || (velocity_angle < PI / 2 && gear < 0 && speed > 0.0001f))
            w -= change;
        else if (gear != 0)
            follow = true;
    }
    else if (control_mode == VEHCONTROL_TRACKS)
        follow = true;
    if (follow) {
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
    }
    float new_rotations = rotations + w * dt / (engine_inertia * 6.283185f);
    rotations = new_rotations;
    if (changed && (!(gear_flags & GEARF_SLIPPING) || within)) {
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
    if (gear_flags & GEARF_DISENGAGING) {
        clutch_engagement = clutch_engagement - dt * clutch_disengage_rate;
        if (clutch_engagement <= 0.0f) {
            clutch_engagement = 0.0f;
            gear_flags = (gear_flags & ~GEARF_DISENGAGING) | GEARF_ENGAGING;
            if (sounds_enabled)
                GearSnd();
            gear = wanted_gear;
        }
    }
    else if (gear_flags & GEARF_ENGAGING) {
        clutch_engagement = clutch_engagement + dt * clutch_engage_rate;
        if (clutch_engagement > clutch_smoothed) {
            clutch_engagement = clutch_smoothed;
            gear_flags &= ~(GEARF_ENGAGING | GEARF_DISENGAGING);
        }
        else if (clutch_engagement > 1.0f) {
            gear_flags &= ~(GEARF_ENGAGING | GEARF_DISENGAGING);
            clutch_engagement = 1.0f;
        }
    }
    else if (!(gear_flags & (GEARF_SLIPPING | GEARF_CLUTCH_ON)))
        clutch_engagement = clutch_smoothed;
    else if (clutch_smoothed < clutch_engagement)
        clutch_engagement = clutch_smoothed;
}

// PS2 name: one step of the engine and the movement, split into steps of at most cut_time (the PC's takes the
// forces' scale for Move's last two parameters)
// FUNCTION: GAME 0x4e1ce0
bool C_Vehicle::Engine(float dt, float force_f, float force_r)
{
    float drag, downforce_front, downforce_rear;
    if (speed > 0.0f) {
        float sq = speed * speed;
        drag = drag_area * drag_coef * sq * 0.65f;
        downforce_front = downforce_front_area * downforce_front_coef * sq * 0.65f;
        downforce_rear = downforce_rear_area * downforce_rear_coef * sq * 0.65f;
    }
    else {
        drag = 0.0f;
        downforce_front = 0.0f;
        downforce_rear = 0.0f;
    }
    if (brake_value == 0.0f)
        brake_timer = 0.0f;
    S_vector dir = model_dir;
    step_distance = 0.0f;
    start_matrix = model_matrix;
    start_inv_matrix = inv_model_matrix;
    start_pos = model_pos;
    start_dir = model_dir;
    start_up = model_up;
    start_right = model_right;
    if (dt > cut_time) {
        num_steps = (int)(dt / cut_time) + 1;
        step_index = 0;
        float step = dt / num_steps;
        for (int i = 0; i < num_steps; i++)
            Move(step, drag, downforce_front, downforce_rear, force_f, force_r);
    }
    else {
        num_steps = 1;
        step_index = 0;
        Move(dt, drag, downforce_front, downforce_rear, force_f, force_r);
    }
    for (int n = num_wheels; n--; ) {
        S_wheel *w = wheels[n];
        w->bump_distance = w->bump_distance + step_distance;
    }
    dir = model_up.Cross(dir).Cross(model_up);
    float angle = dir.AngleTo(model_dir);
    turn_radius = angle;
    if (angle > 0.0f)
        turn_radius = step_distance / angle;
    if (turn_radius > 0.0f && turn_radius < min_turn_radius) {
        bool blocked = false;
        for (int i = num_wheels; i--; ) {
            if ((wheels[i]->flags & WHEELF_SKIDDING) || (wheels[i]->flags & WHEELF_SPINNING)) {
                blocked = true;
                break;
            }
        }
        if (!blocked)
            min_turn_radius = turn_radius;
    }
    if (steer != 0.0f && speed < 2.0f && fabs(turn_radius) < 0.001f)
        turn_radius = min_turn_radius;
    if (steer < 0.0f)
        turn_radius = -turn_radius;
    time_step = dt;
    return true;
}

// One step of the vehicle's motion (PS2 name; Engine's drag, two down forces and drive forces): the wheels' grip limits
// and drive, the down forces, the drag and the speed limiter's brake, then each wheel's forces within its friction
// ellipse summed into the force and torque, the hold at a standstill, the integration of the velocities and of the
// model's place, the body's collisions (BodyCollision, the step taken back on a hit), the matrices, the steering
// towards a target, the wheels' collisions and the engine's revolutions. The tyre's curve is written out at each use,
// not through a reference.
// FUNCTION: GAME 0x4e2090
bool C_Vehicle::Move(float dt, float drag_force, float downforce_front, float downforce_rear, float force_f,
                     float force_r)
{
    float max_force = 0.0f;
    S_vector max_dir(0.0f, 0.0f, 0.0f);
    S_vector down;
    down = -model_up;
    step_index++;
    S_vector force(0.0f, 0.0f, 0.0f);
    S_vector torque(0.0f, 0.0f, 0.0f);
    bool odd = false;
    float drive_speed = rotations / gear_ratios[gear] * drive_wheel_circumference;
    float sum_b = 0.0f;
    float sum_a = 0.0f;
    // The volatile reads keep the original operand order for speed and grip in VC6.
    int i = num_wheels;
    if (num_wheels != 0)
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
                        if (w->flags & WHEELF_SPINNING)
                        {
                            float t;
                            if ((const volatile float &)speed + w->spin_speed < drive_speed)
                                t = 1.0f;
                            else
                            {
                                t = (drive_speed - speed) / w->spin_speed;
                                if (t < 0.0f)
                                    t = 0.0f;
                            }
                            if (t > w->spin)
                                w->spin += dt * w->spin_rate;
                            if (t < w->spin)
                                w->spin = t;
                            w->grip_long = (w->flat_grip_long_max - w->flat_grip_long_range * w->spin) * w->spring_force;
                            w->grip_lat = (w->flat_grip_lat_max - w->flat_grip_lat_range * w->spin) * w->spring_force;
                        }
                        else
                        {
                            w->grip_long = w->flat_grip_long_max * w->spring_force;
                            w->grip_lat = w->flat_grip_lat_max * w->spring_force;
                        }
                        if ((w->flags & WHEELF_HARD_SLIP) || (w->flags & WHEELF_LOCKED))
                        {
                            w->grip_long = (const volatile float &)w->grip_long * w->flat_skid_factor;
                            w->grip_lat = (const volatile float &)w->grip_lat * w->flat_skid_factor;
                        }
                    }
                    else
                    {
                        if (w->flags & WHEELF_SPINNING)
                        {
                            float t;
                            if ((const volatile float &)speed + w->spin_speed < drive_speed)
                                t = 1.0f;
                            else
                            {
                                t = (drive_speed - speed) / w->spin_speed;
                                if (t < 0.0f)
                                    t = 0.0f;
                            }
                            if (t > w->spin)
                                w->spin += dt * w->spin_rate;
                            if (t < w->spin)
                                w->spin = t;
                            w->grip_long = (w->grip_long_max - w->grip_long_range * w->spin) * w->spring_force;
                            w->grip_lat = (w->grip_lat_max - w->grip_lat_range * w->spin) * w->spring_force;
                        }
                        else
                        {
                            w->grip_long = w->grip_long_max * w->spring_force;
                            w->grip_lat = w->grip_lat_max * w->spring_force;
                        }
                        if ((w->flags & WHEELF_HARD_SLIP) || (w->flags & WHEELF_LOCKED))
                        {
                            w->grip_long = (const volatile float &)w->grip_long * w->skid_factor;
                            w->grip_lat = (const volatile float &)w->grip_lat * w->skid_factor;
                        }
                    }
                }
                else
                {
                    if (w->flags & WHEELF_PUNCTURED)
                    {
                        if (w->flags & WHEELF_SPINNING)
                        {
                            float t;
                            if ((const volatile float &)speed + w->spin_speed < drive_speed)
                                t = 1.0f;
                            else
                            {
                                t = (drive_speed - speed) / w->spin_speed;
                                if (t < 0.0f)
                                    t = 0.0f;
                            }
                            if (t > w->spin)
                                w->spin += dt * w->spin_rate;
                            if (t < w->spin)
                                w->spin = t;
                            w->grip_long =
                                ((*v_tyre[w->tyre].surfaces)[w->surface].curve[1].grip_long_max -
                                 (*v_tyre[w->tyre].surfaces)[w->surface].curve[1].grip_long_range * w->spin) *
                                w->spring_force;
                            w->grip_lat =
                                ((*v_tyre[w->tyre].surfaces)[w->surface].curve[1].grip_lat_max -
                                 (*v_tyre[w->tyre].surfaces)[w->surface].curve[1].grip_lat_range * w->spin) *
                                w->spring_force;
                        }
                        else
                        {
                            w->grip_long =
                                (*v_tyre[w->tyre].surfaces)[w->surface].curve[1].grip_long_max * w->spring_force;
                            w->grip_lat =
                                (*v_tyre[w->tyre].surfaces)[w->surface].curve[1].grip_lat_max * w->spring_force;
                        }
                        if ((w->flags & WHEELF_HARD_SLIP) || (w->flags & WHEELF_LOCKED))
                        {
                            w->grip_long *= (*v_tyre[w->tyre].surfaces)[w->surface].curve[1].skid_factor;
                            w->grip_lat *= (*v_tyre[w->tyre].surfaces)[w->surface].curve[1].skid_factor;
                        }
                    }
                    else
                    {
                        if (w->flags & WHEELF_SPINNING)
                        {
                            float t;
                            if ((const volatile float &)speed + w->spin_speed < drive_speed)
                                t = 1.0f;
                            else
                            {
                                t = (drive_speed - speed) / w->spin_speed;
                                if (t < 0.0f)
                                    t = 0.0f;
                            }
                            if (t > w->spin)
                                w->spin += dt * w->spin_rate;
                            if (t < w->spin)
                                w->spin = t;
                            w->grip_long =
                                ((*v_tyre[w->tyre].surfaces)[w->surface].curve[0].grip_long_max -
                                 (*v_tyre[w->tyre].surfaces)[w->surface].curve[0].grip_long_range * w->spin) *
                                w->spring_force;
                            w->grip_lat =
                                ((*v_tyre[w->tyre].surfaces)[w->surface].curve[0].grip_lat_max -
                                 (*v_tyre[w->tyre].surfaces)[w->surface].curve[0].grip_lat_range * w->spin) *
                                w->spring_force;
                        }
                        else
                        {
                            w->grip_long =
                                (*v_tyre[w->tyre].surfaces)[w->surface].curve[0].grip_long_max * w->spring_force;
                            w->grip_lat =
                                (*v_tyre[w->tyre].surfaces)[w->surface].curve[0].grip_lat_max * w->spring_force;
                        }
                        if ((w->flags & WHEELF_HARD_SLIP) || (w->flags & WHEELF_LOCKED))
                        {
                            w->grip_long *= (*v_tyre[w->tyre].surfaces)[w->surface].curve[0].skid_factor;
                            w->grip_lat *= (*v_tyre[w->tyre].surfaces)[w->surface].curve[0].skid_factor;
                        }
                    }
                }
                w->grip_long = (const volatile float &)w->grip_long + grip_bonus;
                w->grip_lat = (const volatile float &)w->grip_lat + grip_bonus;
                w->support_force = w->ground_normal * w->spring_force;
                float dot = model_up.Dot(w->ground_normal);
                if (dot < 0.5f)
                    dot = 0.5f;
                w->support_force *= 1.0f / dot;
                if (w->tyre == 0)
                {
                    if (w->flags & WHEELF_PUNCTURED)
                        w->grip_long = Min(w->grip_long, w->flat_grip_max);
                    else
                        w->grip_long = Min(w->grip_long, w->grip_max);
                }
                else
                {
                    if (w->flags & WHEELF_PUNCTURED)
                        w->grip_long = Min(w->grip_long, (*v_tyre[w->tyre].surfaces)[w->surface].curve[1].grip_max);
                    else
                        w->grip_long = Min(w->grip_long, (*v_tyre[w->tyre].surfaces)[w->surface].curve[0].grip_max);
                }
                if (w->tyre == 0)
                {
                    if (w->flags & WHEELF_PUNCTURED)
                        w->grip_lat = Min(w->grip_lat, w->flat_grip_max);
                    else
                        w->grip_lat = Min(w->grip_lat, w->grip_max);
                }
                else
                {
                    if (w->flags & WHEELF_PUNCTURED)
                        w->grip_lat = Min(w->grip_lat, (*v_tyre[w->tyre].surfaces)[w->surface].curve[1].grip_max);
                    else
                        w->grip_lat = Min(w->grip_lat, (*v_tyre[w->tyre].surfaces)[w->surface].curve[0].grip_max);
                }
                if (w->flags & (WHEELF_DRIVE | WHEELF_STRIP))
                {
                    if (odd)
                        sum_b += w->grip_long;
                    else
                        sum_a += w->grip_long;
                }
            }
            else
            {
                w->grip_long = 0.0f;
                w->grip_lat = 0.0f;
                w->support_force.x = 0.0f; // the members one by one, not Zero()
                w->support_force.y = 0.0f;
                w->support_force.z = 0.0f;
                w->slip_sin = 0.0f;
            }
            odd = !odd;
        } while (i != 0);
    }
    if (detail_flags & VEHDETAIL_DOWNFORCE)
    {
        S_vector downforce_pos = downforce_front_pos * model_matrix;
        // The front cross product uses the X force still on the x87 stack. Its Y and Z
        // components have already been stored as floats. The rear force uses three floats.
        double front_x = (double)down.x * downforce_front;
        force.x = (float)front_x;
        force.y = down.y * downforce_front;
        force.z = down.z * downforce_front;
        downforce_pos -= world_pos;
        S_vector moment(force.y * downforce_pos.z - force.z * downforce_pos.y,
                        (float)(force.z * downforce_pos.x - front_x * downforce_pos.z),
                        (float)(front_x * downforce_pos.y - force.y * downforce_pos.x));
        torque = moment;
        downforce_pos = downforce_rear_pos * model_matrix;
        S_vector rear_force;
        rear_force = down * downforce_rear;
        force += rear_force;
        torque += rear_force.Cross(downforce_pos - world_pos);
    }
    float neg_drag = -drag_force;
    S_vector normal_sum;
    normal_sum.z = normal_sum.y = normal_sum.x = 0.0f;
    S_vector drag;
    drag = velocity_dir * neg_drag;
    float drive_f = force_f;
    force += drag;
    float max_drive = gear_ratios[gear] * clutch_engagement * clutch_moment * power_boost * 0.5f;
    if (fabs(force_f) > max_drive)
    {
        if (force_f < 0.0f)
            drive_f = -max_drive;
        else
            drive_f = max_drive;
    }
    if (control_mode != VEHCONTROL_NORMAL && control_mode != VEHCONTROL_FIXED_STEERING)
    {
        if (drive_speed < speed)
        {
            if (velocity_angle < PI / 2)
                drive_f = -max_drive;
            else
                drive_f = max_drive;
        }
    }
    else
    {
        if (fabs(drive_speed - speed) > 2.0)
        {
            if (drive_speed > speed)
                drive_f = max_drive;
            else
                drive_f = -max_drive;
        }
        if ((velocity_angle < PI / 2 && gear < 0) || (velocity_angle > PI / 2 && gear > 0))
            drive_f = max_drive;
    }
    if (control_mode == VEHCONTROL_NORMAL && !has_strips && num_drive_wheels != 0.0f)
        drive_f = drive_f / (num_drive_wheels * 0.5f);
    float drive_r = force_r;
    if (fabs(force_r) > max_drive)
    {
        if (force_r < 0.0f)
            drive_r = -max_drive;
        else
            drive_r = max_drive;
    }
    if (control_mode != VEHCONTROL_NORMAL && control_mode != VEHCONTROL_FIXED_STEERING)
    {
        if (drive_speed < speed)
        {
            if (velocity_angle < PI / 2)
                drive_r = -max_drive;
            else
                drive_r = max_drive;
        }
    }
    else
    {
        if (fabs(drive_speed - speed) > 2.0)
        {
            if (drive_speed > speed)
                drive_r = max_drive;
            else
                drive_r = -max_drive;
        }
        if ((velocity_angle < PI / 2 && gear < 0) || (velocity_angle > PI / 2 && gear > 0))
            drive_r = max_drive;
    }
    if (control_mode == VEHCONTROL_NORMAL && !has_strips && num_drive_wheels != 0.0f)
        drive_r = drive_r / (num_drive_wheels * 0.5f);
    bool saved_limiter = antilock;
    float saved_brake = brake_value;
    wheel_grip_moment = 0.0f;
    if (speed > speed_limit && speed_limit + 2.8f > speed)
    {
        antilock = true;
        brake_value = 1.0f;
    }
    S_matrix inv = inv_model_matrix;
    brake_force_max = 0.0f;
    side_force_max = 0.0f;
    inv(3).x = 0.0f; // a direction's matrix: no translation
    inv(3).y = 0.0f;
    inv(3).z = 0.0f;
    S_vector local_angvel = angular_velocity * inv;
    S_vector dir;
    S_vector hold_force;
    int j;
    float sum_up = 0.0f;
    drive_wheel_grounded = false;
    bool moved = false;
    odd = false;
    i = num_wheels;
    if (i != 0) {
        do {
        S_wheel *w = wheels[--i];
        w->flags &= ~(WHEELF_HARD_SLIP | WHEELF_SPINNING | WHEELF_LOCKED | WHEELF_SKIDDING);
        if ((w->flags & WHEELF_COLLISION) && !(w->flags & WHEELF_DROPPED_OUT)) {
            moved = true;
            float along = w->ground_velocity.Dot(w->roll_dir);
            dir = w->roll_dir * along - w->ground_velocity;
            if (handbrake_value < 0.001f || !(w->flags & WHEELF_HANDBRAKE)) {
                w->slip_sin = (float)sin(w->roll_dir.AngleTo(w->ground_velocity));
                if (dir.Magnitude() > 1.0f) {
                    if (w->slip_sin > w->skid_angle && w->ground_velocity.Magnitude2() > 0.0001f)
                        w->flags |= WHEELF_SKIDDING;
                    if (w->slip_sin > 0.6f && w->ground_velocity.Magnitude2() > 225.0f)
                        w->flags |= WHEELF_HARD_SLIP;
                    dir.Normalize();
                }
                if (w->tyre == 0) {
                    if (w->flags & WHEELF_PUNCTURED) {
                        if (w->slip_sin < w->flat_slip_angle)
                            dir *= w->slip_sin / w->flat_slip_angle;
                    } else {
                        if (w->slip_sin < w->slip_angle)
                            dir *= w->slip_sin / w->slip_angle;
                    }
                } else {
                    float slip = w->slip_sin;
                    float *p;
                    if (w->flags & WHEELF_PUNCTURED)
                        p = &(*v_tyre[w->tyre].surfaces)[w->surface].curve[1].angle;
                    else
                        p = &(*v_tyre[w->tyre].surfaces)[w->surface].curve[0].angle;
                    if (slip < *p)
                        dir *= w->slip_sin / *p;
                }
            }
            dir *= w->grip_lat;
            float len = dir.Magnitude();
            S_vector t = w->roll_dir;
            float rolling;
            if (w->tyre == 0)
                rolling = (w->flags & WHEELF_PUNCTURED) ? w->flat_rolling_friction : w->rolling_friction;
            else if (w->flags & WHEELF_PUNCTURED)
                rolling = (*v_tyre[w->tyre].surfaces)[w->surface].curve[1].rolling_friction;
            else
                rolling = (*v_tyre[w->tyre].surfaces)[w->surface].curve[0].rolling_friction;
            rolling = rolling / w->radius * w->spring_force;
            if (w->flags & WHEELF_ROLLING_FORWARD)
                rolling = -rolling;
            // At 0x4e34ba X uses the running product. Y and Z reload the float.
            float rounded = rolling;
            t.x *= rolling;
            t.y *= (const volatile float &)rounded;
            t.z *= (const volatile float &)rounded;
            dir += t;
            if (handbrake_value > 0.0f && (w->flags & WHEELF_HANDBRAKE)) {
                if (handbrake_lock) {
                    dir = w->ground_velocity * -w->grip_long;
                    w->flags |= WHEELF_LOCKED;
                } else {
                    if (handbrake_value > w->grip_long)
                        w->flags |= WHEELF_LOCKED;
                    if (w->flags & WHEELF_ROLLING_FORWARD)
                        dir += w->roll_dir * -handbrake_value;
                    else
                        dir += w->roll_dir * handbrake_value;
                }
                if (w->ground_velocity.Magnitude2() > 1.0f && (w->flags & WHEELF_LOCKED))
                    w->flags |= WHEELF_SKIDDING;
            }
            float brake_tmp = brake_value;
            bool released = false;
            if (stability_control) {
                if (local_angvel.y > 0.0f) {
                    if (i == 1) {
                        S_wheel *o = wheels[num_wheels - 2];
                        if (o->slip_angle + 0.01745328f < o->slip_sin) {
                            dir.Zero();
                            brake_value = 1.0f;
                            released = true;
                        }
                    }
                } else if (i == 0) {
                    S_wheel *o = wheels[num_wheels - 1];
                    if (o->slip_angle + 0.01745328f < o->slip_sin) {
                        dir.Zero();
                        brake_value = 1.0f;
                        released = true;
                    }
                }
            }
            if (released || brake_value > 0.0f) {
                float scale = w->brake_force * brake_value;
                if (antilock || released) {
                    float v = w->grip_long - dir.Magnitude() * 0.7f;
                    if (v < 0.0f)
                        v = 0.0f;
                    if (scale > v)
                        scale = v;
                }
                if (scale > w->grip_long || ((gear_flags & (GEARF_IDLE | GEARF_CLUTCH_ON)) && speed < 0.7f)) {
                    w->flags |= WHEELF_LOCKED;
                    if (w->ground_velocity.Magnitude2() > 1.0f)
                        w->flags |= WHEELF_SKIDDING;
                    dir = w->ground_velocity * -w->grip_long;
                } else {
                    if (w->flags & WHEELF_ROLLING_FORWARD)
                        dir += w->roll_dir * -scale;
                    else
                        dir += w->roll_dir * scale;
                }
            }
            brake_value = brake_tmp;
            if ((w->flags & (WHEELF_DRIVE | WHEELF_STRIP)) && gear != 0) {
                if (((vehicle_flags & VEHF_GEAR_HOLD) && power_forward == 0.0f && power_reverse == 0.0f) ||
                    !engine_on) {
                    dir = w->ground_velocity * -w->grip_long;
                } else {
                    float drive;
                    if (!has_strips) {
                        if (odd)
                            drive = drive_f / w->radius;
                        else
                            drive = drive_r / w->radius;
                    } else {
                        if (odd)
                            drive = drive_f * w->grip_long / (sum_b * w->radius);
                        else
                            drive = drive_r * w->grip_long / (sum_a * w->radius);
                    }
                    if (gear >= traction_control_gear) {
                        float lat_sq = w->grip_lat * w->grip_lat;
                        float long_sq = w->grip_long * w->grip_long;
                        float g = (float)sqrt((long_sq * lat_sq - long_sq * len * len) / lat_sq);
                        if (drive > g)
                            drive = g;
                    }
                    if (fabs(drive_speed - speed) > 2.0) {
                        if (fabs(drive) > w->grip_long) {
                            if (w->ground_velocity.Magnitude2() > 0.1f)
                                w->flags |= WHEELF_SKIDDING;
                            w->flags |= WHEELF_SPINNING;
                            wheelspin = true;
                        }
                    }
                    if (control_mode == VEHCONTROL_NORMAL || control_mode == VEHCONTROL_FIXED_STEERING) {
                        if (gear > 0) {
                            if (velocity_angle < PI / 2)
                                dir += w->roll_dir * drive;
                            else
                                dir += w->roll_dir * (float)fabs(drive);
                        } else if (gear < 0) {
                            if (velocity_angle > PI / 2)
                                dir += w->roll_dir * -drive;
                            else
                                dir += w->roll_dir * -(float)fabs(drive);
                        }
                    } else {
                        dir += w->roll_dir * drive;
                    }
                    sum_up += (float)fabs(drive);
                }
            }
            w->unknown_17c = 0.0f;
            w->unknown_180 = 0.0f;
            float tn = (float)tan(dir.AngleTo(w->roll_dir) - PI / 2);
            float px = (float)sqrt(w->grip_long * w->grip_long + w->grip_lat * w->grip_lat * tn * tn) *
                       (w->grip_long / (w->grip_long * w->grip_long + w->grip_lat * w->grip_lat * tn * tn)) *
                       w->grip_lat;
            float py = px * tn;
            float limit = (float)sqrt(py * py + px * px);
            float mag = dir.Magnitude();
            if (mag > limit) {
                dir.Normalize();
                dir *= limit;
            } else {
                float r = mag / limit;
                px *= r;
                float ang = (float)acos(px / w->grip_lat);
                w->unknown_17c = (float)sin(ang) * (r * py);
                w->unknown_180 = (float)cos(ang) * px;
            }
            brake_force_max += w->grip_long < w->brake_force ? w->grip_long : w->brake_force;
            side_force_max += (const volatile float &)w->grip_lat;
            w->tyre_force = dir;
            if (w->flags & (WHEELF_DRIVE | WHEELF_STRIP)) {
                drive_wheel_grounded = true;
                const float &rad = w->radius;
                if (control_mode == VEHCONTROL_NORMAL || control_mode == VEHCONTROL_FIXED_STEERING)
                    wheel_grip_moment += w->grip_long * rad;
                else if (control_mode == VEHCONTROL_TRACKS)
                    wheel_grip_moment += fabs(odd ? power_forward_applied : power_reverse_applied) * (w->grip_long * rad);
            }
            force += w->support_force;
            torque += w->support_force.Cross(w->contact_pos - world_pos);
            force += w->tyre_force;
            torque += w->tyre_force.Cross(w->world_pos - world_pos);
            normal_sum += w->ground_normal;
        }
        odd = !odd;
        } while (i != 0);
    }
    antilock = saved_limiter;
    brake_value = saved_brake;
    force += force_sum;
    torque += torque_sum;
    if (speed < 3.0f && moved) {
        S_matrix im = inv_model_matrix;
        im(3).Zero();
        S_vector vb(0.0f, 0.0f, 0.0f);
        float sum_a0 = 0.0f;
        float len = 0.0f;
        for (i = num_wheels; i != 0;) {
            S_wheel *w = wheels[--i];
            if ((w->flags & WHEELF_COLLISION) && !(w->flags & WHEELF_DROPPED_OUT)) {
                vb += w->support_force;
                sum_a0 += wheels[i]->grip_long;
                len += wheels[i]->grip_lat;
            }
        }
        float remaining = sum_a0 - sum_up;
        vb = vb * im;
        S_vector step = weight_force * im;
        step.x += vb.x;
        step.z += vb.z;
        hold_force.y = 0.0f;
        hold_force.z = 0.0f;
        if (fabs(step.x) > len)
            step.x = step.x > 0.0f ? len : -len;
        hold_force.x = -((1.0f - speed / 3.0f) * step.x);
        if (gear != 0 && speed < 2.0f && power_forward < 0.3f && power_reverse < 0.3f) {
            for (j = num_wheels; j--;) {
                uint f = wheels[j]->flags;
                if ((f & (WHEELF_DRIVE | WHEELF_STRIP)) && (f & WHEELF_COLLISION) && (f & WHEELF_SKIDDING))
                    break;
            }
            if (j < 0) {
                if (fabs(step.z) > remaining) {
                    if (step.z > 0.0f)
                        step.z = remaining;
                    else
                        step.z = -remaining;
                }
                hold_force.z = -((1.0f - speed * 0.5f) * step.z);
            }
        }
        im = model_matrix;
        im(3).x = im(3).y = im(3).z = 0.0f; // the members in a chain, not Zero()
        hold_force *= im;
        force += hold_force;
    }
    force += weight_force;
    velocity += force * (dt / mass);
    velocity_dir = velocity;
    velocity_dir.Normalize();
    if ((vehicle_flags & VEHF_GEAR_HOLD) && drive_wheel_grounded && !wake_request) {
        if (drive_r + drive_f < 0.0f) {
            normal_sum.NormalizeStepwiseZYX();
            if (normal_sum.Dot(model_up) > 0.98f) {
                velocity.Zero();
                velocity_dir.Zero();
            }
        }
    }
    S_vector tq = torque;
    tq *= inv_model_rot_matrix;
    tq *= inv_inertia;
    tq *= model_rot_matrix;
    angular_velocity += tq * dt;
    S_vector step = velocity * dt;
    step_distance += step.Magnitude();
    S_vector old_up;
    // The torque and force accumulators are dead here. VC6 reuses their slots
    // for the two axes that may need restoring after BodyCollision.
    S_vector &old_dir = torque;
    S_vector &old_right = force;
    S_vector old_pos = model_pos;
    old_dir = model_dir;
    old_up = model_up;
    old_right = model_right;
    // Keep the cross products in both quaternion updates out of line in VC6.
    VC6_LIMIT_INLINING(5);
    S_quat q, t;
    S_vector turn, spin;
    S_matrix t_to, t_from;
    {
        turn = angular_velocity * dt;
        spin = turn * inv;
        t.Make(model_right, spin.x);
        q = t;
        t.Make(model_up, spin.y);
        q *= t;
        t.Make(model_dir, spin.z);
        q *= t;
        inv = q.RotationMatrix();
        model_dir *= inv;
        model_up *= inv;
        t_to.Identity();
        t_from.Identity();
        t_to(3).x = world_pos.x;
        t_to(3).y = world_pos.y;
        t_to(3).z = world_pos.z;
        t_from(3).x = -world_pos.x;
        t_from(3).y = -world_pos.y;
        t_from(3).z = -world_pos.z;
        inv = t_from * inv;
        inv = inv * t_to;
    }
    model_right = GetModelUp().Cross(GetModelDir());
    model_up = GetModelDir().Cross(GetModelRight());
    model_right.Normalize();
    model_up.Normalize();
    model_dir.Normalize();
    model_pos *= inv;
    model_pos += step;
    model_frame->SetPos(model_pos);
    model_frame->SetDir1(GetModelDir(), GetModelUp());
    bool old_body_hit = body_hit;
    body_hit = false;
    if (detail_flags & VEHDETAIL_BODY_COLLS) {
        bool posed = true;
        S_vector actor_push;
        if (detail_flags & VEHDETAIL_BODY_COLLS_EACH_STEP) {
            start_matrix = model_matrix;
            start_inv_matrix = inv_model_matrix;
        } else if (step_index == num_steps) {
            old_pos = start_pos;
            old_dir = start_dir;
            old_up = start_up;
            old_right = start_right;
        } else
            posed = false;
        if (posed && (velocity.Magnitude() > 0.1f || angular_velocity.Magnitude() > 0.05f || wake_request || old_body_hit)) {
            normal_sum.Zero();
            actor_push.Zero();
            body_hit = BodyCollision(&body_colls, normal_sum, actor_push, max_force, max_dir, old_up, (int)(dt * 1000.0f));
        }
        if (posed && body_hit) {
            model_pos = old_pos;
            model_dir = old_dir;
            model_up = old_up;
            model_right = old_right;
            model_frame->SetPos(model_pos);
            model_frame->SetDir1(model_dir, model_up);
            S_vector disp2(dt * velocity.x, dt * velocity.y, dt * velocity.z);
            turn = S_vector(dt * angular_velocity.x, dt * angular_velocity.y, dt * angular_velocity.z);
            S_matrix rm = start_inv_matrix;
            rm(3).x = rm(3).y = rm(3).z = 0.0f;
            spin = turn * rm;
            t.Make(model_right, spin.x);
            q = t;
            t.Make(model_up, spin.y);
            q *= t;
            t.Make(model_dir, spin.z);
            q *= t;
            rm = q.RotationMatrix();
            model_dir *= rm;
            model_up *= rm;
            t_to.Identity();
            t_from.Identity();
            t_to(3).x = world_pos.x;
            t_to(3).y = world_pos.y;
            t_to(3).z = world_pos.z;
            t_from(3).x = -world_pos.x;
            t_from(3).y = -world_pos.y;
            t_from(3).z = -world_pos.z;
            rm = t_from * rm;
            rm = rm * t_to;
            model_right = model_up.Cross(model_dir);
            model_up = model_dir.Cross(model_right);
            model_right.Normalize();
            model_up.Normalize();
            model_dir.Normalize();
            model_pos *= rm;
            model_pos += disp2;
            if (old_body_hit) {
                bool moved = false;
                if (normal_sum.Magnitude2ZYX() > 0.0025f) {
                    model_pos += normal_sum;
                    moved = true;
                }
                float push_sq = (actor_push.z * actor_push.z + actor_push.x * actor_push.x +
                                 actor_push.y * actor_push.y);
                if (push_sq > 0.0025f && !moved)
                    model_pos += actor_push;
            }
            model_frame->SetPos(model_pos);
            model_frame->SetDir1(model_dir, model_up);
            if (velocity.Magnitude() < 0.2f && angular_velocity.Magnitude() < 0.08f) {
                velocity.Zero();
                angular_velocity.Zero();
                vehicle_flags |= VEHF_AT_REST;
            }
        }
    }
    model_matrix = model_frame->GetMatrix();
    inv_model_matrix = model_matrix;
    inv_model_matrix.Invert();
    model_rot_matrix = model_matrix;
    inv_model_rot_matrix = inv_model_matrix;
    model_rot_matrix(3).Zero();
    inv_model_rot_matrix(3).Zero();
    down = -model_up;
    world_pos = center_of_mass * model_matrix;
    if (steer_to_point) {
        S_vector to = steer_point - model_pos;
        float angle = to.AngleTo(model_dir);
        float steer;
        if (to.Dot(model_right) > 0.0f) {
            steer = angle / steer_max;
            if (steer > 1.0f)
                steer = 1.0f;
        } else {
            steer = angle / steer_max;
            steer = -steer;
            if (steer < -1.0f)
                steer = -1.0f;
        }
        SetSteer(steer);
        UpdateSteeringWheels(dt * 1000.0f);
    }
    S_vector roll_dir;
    roll_speed = 0;
    if (!(velocity.Magnitude() > 0.01f) && !(angular_velocity.Magnitude() > 0.015f) && drive_wheel_grounded && !wake_request) {
        velocity_dir = velocity;
        velocity_dir.Normalize();
        speed = velocity.Magnitude();
        roll_dir = DoWheelsCollision(dt, down, true);
        // At rest the size test and normalization add X last (0x4e65ef).
        if (roll_dir.Magnitude2YZX() > 0.5f) {
            roll_dir.NormalizeTangent();
            roll_speed = fabs(roll_dir.Dot(velocity_dir)) * speed;
        } else
            roll_speed = speed;
        if (power_forward < 0.3f) {
            velocity.Zero();
            velocity_dir.Zero();
            speed = 0.0f;
            angular_velocity.Zero();
        }
        vehicle_flags |= VEHF_AT_REST;
    } else {
        velocity_dir = velocity;
        velocity_dir.Normalize();
        speed = velocity.Magnitude();
        roll_dir = DoWheelsCollision(dt, down, true);
        if (roll_dir.Magnitude2() > 0.5f) {
            roll_dir.Normalize();
            roll_speed = fabs(roll_dir.Dot(velocity_dir)) * speed;
        } else
            roll_speed = speed;
    }
    if (control_mode == VEHCONTROL_NORMAL || control_mode == VEHCONTROL_FIXED_STEERING)
        MotorRot(dt, force_f + force_r);
    else if (control_mode == VEHCONTROL_TRACKS) {
        float x = power_forward_applied > 0.0f ? force_f : -force_f;
        MotorRot(dt, x + x);
    }
    velocity_angle = model_dir.AngleTo(velocity);
    return true;
}

// Where the line from a wheel's hub along dir meets the plane of normal n and distance d: false for a line parallel to
// it (the name is ours). A helper the original inlines at each wheel loop's three planes, its nested calls starved
static inline bool RayPlane(const S_vector &from, const S_vector &dir, const S_plane &plane, S_vector &p)
{
    float t = dir.Dot(plane.normal);
    if (fabs(t) < MRG_ZERO)
        return false;
    t = -((plane.normal.Dot(from) + plane.d) / t);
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
    uint flags;
    int front_hit = 0;
    int back_hit = 0;
    S_vector result(0.0f, 0.0f, 0.0f);
    bool resting = false;
    S_vector p, nrm, dvel_sum, dang_sum, r;
    struct S_wheel_ray
    {
        S_vector dir, from;
    } ray;
    S_plane front, back;
    int i, count;
    if (num_wheels && !(vehicle_flags & VEHF_ON_BRIDGE))
    {
        bool moving = true;
        if (speed < 1.5626f)
        {
            for (i = num_wheels; i--;)
            {
                S_wheel *w = wheels[i];
                if (!(w->flags & WHEELF_DROPPED_OUT) &&
                    (w->ground_velocity.Magnitude2() > 1.5625f || w->rest_travel.Magnitude2() > 0.0025f))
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
                // Resting wheels use their own contact planes instead of the two shared axle planes.
                front.normal = w->ground_normal;
                front.d = -front.normal.Dot(w->contact_pos);
                r = S_vector(1.0f, 0.0f, 0.0f);
                ray.from = (r * w->cam_offset + w->pos) * model_matrix;
                if (w->flags & WHEELF_PUNCTURED)
                    ray.dir = gravity * (w->radius_2 + w->spring_length + w->bump.z);
                else
                    ray.dir = gravity * (w->radius + w->spring_length + w->bump.z);
                if (!RayPlane(ray.from, ray.dir, front, p))
                    continue;
                S_vector diff = p - ray.from;
                // An unordered distance also fails the reach test at 0x4e6e79.
                if (!(diff.Magnitude2() <= ray.dir.Magnitude2()))
                    continue;
                w->flags |= WHEELF_RESTING;
                w->contact_pos = p;
                r = p - ray.from;
                if (w->flags & WHEELF_PUNCTURED)
                    r += model_up * (w->radius_2 + w->bump.z);
                else
                    r += model_up * (w->radius + w->bump.z);
                // The resting-wheel update loads r.z before the ray origin at 0x4e6fc3.
                r.AddWithSavedZ(ray.from);
                w->roll_travel += r - w->world_pos;
                w->rest_travel += r - w->world_pos;
                w->world_pos = r;
            }
        }
        else if (!(detail_flags & VEHDETAIL_WHEEL_RAYS))
        {
            ray.dir = gravity * 3.0f;
            ray.from = front_axle_pos * model_matrix;
            front_hit = gifCollision.TestLineV(ray.from, ray.dir, &p, &front.normal, wheel_coll_flags, wheel_coll_flags2);
            if (front_hit)
                front.d = -(p.Dot(front.normal));
            ray.from = rear_axle_pos * model_matrix;
            back_hit = gifCollision.TestLineV(ray.from, ray.dir, &p, &back.normal, wheel_coll_flags, wheel_coll_flags2);
            if (back_hit)
                back.d = -(p.Dot(back.normal));
        }
    }

    for (i = num_wheels; i--;)
    {
        S_wheel *w = wheels[i];
        if (w->flags & WHEELF_DROPPED_OUT)
            continue;
        if (w->flags & WHEELF_RESTING && !(vehicle_flags & VEHF_ON_BRIDGE))
            continue;
        if (w->flags & WHEELF_PUNCTURED)
            ray.dir = gravity * (w->radius_2 + w->spring_length + w->bump.z);
        else
            ray.dir = gravity * (w->radius + w->spring_length + w->bump.z);
        ray.from = (S_vector(1.0f, 0.0f, 0.0f) * w->cam_offset + w->pos) * model_matrix;
        int hit;
        if (!(detail_flags & VEHDETAIL_WHEEL_RAYS) && !resting)
        {
            if (w->pos.z > empty_center_of_mass.z)
            {
                hit = front_hit;
                if (hit)
                {
                    if (!RayPlane(ray.from, ray.dir, front, p))
                        hit = 0;
                    else
                    {
                        r = p - ray.from;
                        if (r.Magnitude2() > ray.dir.Magnitude2())
                            hit = 0;
                        else
                            nrm = front.normal;
                    }
                }
            }
            else
            {
                hit = back_hit;
                if (hit)
                {
                    if (!RayPlane(ray.from, ray.dir, back, p))
                        hit = 0;
                    else
                    {
                        r = p - ray.from;
                        if (r.Magnitude2() > ray.dir.Magnitude2())
                            hit = 0;
                        else
                            nrm = back.normal;
                    }
                }
            }
        }
        else
            hit = gifCollision.TestLineV(ray.from, ray.dir, &p, &nrm, wheel_coll_flags, wheel_coll_flags2);
        w->ground_coll = (g_collision_header *)hit;
        if (callback_CFW && hit)
            hit = (int)callback_CFW(callback_context, (const void *)hit, i);
        if (hit && w->tyre_id >= 0)
        {
            w->ground_normal = nrm;
            w->contact_pos = p;
            r = p - ray.from;
            if (w->flags & WHEELF_PUNCTURED)
                r += model_up * (w->radius_2 + w->bump.z);
            else
                r += model_up * (w->radius + w->bump.z);
            w->flags |= WHEELF_COLLISION;
            flags = w->flags;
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
                w->bump_distance = w->bump.y + w->bump.x + 1.0f;
            }
            if (w->tyre > 0 && w->surface < 0)
            {
                w->contact_pos = ray.from + ray.dir + model_up * w->bump.z;
                if (flags & WHEELF_PUNCTURED)
                    r = model_up * (w->radius_2 + w->bump.z) + ray.dir;
                else
                    r = model_up * (w->radius + w->bump.z) + ray.dir;
                w->flags = flags & ~WHEELF_COLLISION;
            }
            w->material = material;
        }
        else
        {
            // Keep the vector constructor calls at 0x4e7ab2, 0x4e7b05 and 0x4e7b40.
            VC6_LIMIT_INLINING(5);
            flags = w->flags;
            const float &bump_z = w->bump.z;
            w->contact_pos = ray.from + ray.dir + model_up * bump_z;
            if (flags & WHEELF_PUNCTURED)
                r = model_up * (w->radius_2 + w->bump.z) + ray.dir;
            else
                r = model_up * (w->radius + w->bump.z) + ray.dir;
            w->flags = flags & ~WHEELF_COLLISION;
        }
        // At 0x4e7b73 VC6 loads the ray origin before X and keeps Y on the x87 stack.
        r.x = r.x + ray.from.x;
        r.y += ray.from.y;
        r.z = (const volatile float &)r.z + ray.from.z;
        w->roll_travel += r - w->world_pos;
        w->world_pos = r;
        w->rest_travel.Zero();
    }

    // The axle and airborne projection both pass a separate copy to Cross (0x4e875f, 0x4e8847).
    S_vector wheel_vector;
    count = 0;
    dvel_sum.Zero();
    dang_sum.Zero();
    for (i = num_wheels; i--;)
    {
        S_wheel *w = wheels[i];
        if (!(w->flags & WHEELF_DROPPED_OUT))
        {
        // The original reuses the wheel offset for the clamped local position at 0x4e7cab.
        r = w->world_pos * inv_model_matrix;
        r.x = w->pos.x;
        r.z = w->pos.z;
        if (r.y > w->pos.y)
            r.y = w->pos.y;
        w->parent->SetPos(r);
        float comp = w->pos.y - r.y;
        float vel = (w->compression - comp) / time;
        if (comp <= 0.0f && settle)
        {
            comp = 0.0f;
            if (!(w->flags & WHEELF_BOTTOMED))
            {
                w->flags |= WHEELF_BOTTOMED;
                S_vector arm;
                arm = w->contact_pos - world_pos;
                S_vector vp = velocity;
                // The cross product at 0x4e7dc5 keeps its first two components in x87 registers.
                vp -= S_vector(angular_velocity.y * arm.z - angular_velocity.z * arm.y,
                               angular_velocity.z * arm.x - angular_velocity.x * arm.z,
                               angular_velocity.x * arm.y - angular_velocity.y * arm.x);
                if (vp.Dot(w->ground_normal) < 0.0f)
                {
                    float closing = fabs(vp.Dot(w->ground_normal) * -1.0f);
                    S_vector cr = arm.Cross(w->ground_normal);
                    cr *= inv_model_rot_matrix;
                    cr *= inv_inertia;
                    cr *= model_rot_matrix;
                    const float projected = w->ground_normal.Dot(cr.Cross(arm));
                    const float inv_mass = 1.0f / mass;
                    float den = projected + inv_mass;
                    if (fabs(den) < 1e-6f)
                        den = 1e-6f;
                    const float j = closing / den;
                    S_vector impulse;
                    impulse = w->ground_normal * j;
                    // At 0x4e80c2 the cross product uses a separate copy of the impulse passed to callback_WC.
                    const S_vector impulse_for_rotation = impulse;
                    const double scale = inv_mass;
                    dvel_sum += impulse * scale;

                    cr = arm.Cross(impulse_for_rotation);
                    cr *= inv_model_rot_matrix;
                    cr *= inv_inertia;
                    cr *= model_rot_matrix;
                    dang_sum -= cr;
                    count++;
                    float force = impulse.MagnitudeXYZ();
                    if (detail_flags & VEHDETAIL_DEFORM)
                        Deform(w->world_pos, model_up,0.2f, force, 0, NULL);
                    if (detail_flags & VEHDETAIL_DAMAGE)
                    {
                        DamageVehicle(force);
                        if (callback_WC)
                            callback_WC(callback_context, impulse, impulse, w->world_pos, 0.2f, vp, NULL, NULL, false);
                    }
                    if (detail_flags & VEHDETAIL_PLAYER && sounds_enabled)
                    {
                        if (impulse.MagnitudeXYZ() * (1.0f / mass) > 1.4f)
                            WheelSnd();
                    }
                }
            }
        }
        else
            w->flags &= ~WHEELF_BOTTOMED;

        if (vel >= 0.0f)
        {
            w->spring_force = (w->spring_length - comp) * w->spring_stiffness;
            if (!(w->flags & WHEELF_BOTTOMED))
                w->spring_force = vel * w->damping_extend + (w->spring_length - comp) * w->spring_stiffness;
        }
        else
            w->spring_force = (w->spring_length - comp) * w->spring_stiffness + vel * w->damping_compress;
        if (w->spring_force < 0.0f)
            w->flags &= ~WHEELF_COLLISION;
        w->compression = comp;
        if (w->flags & WHEELF_COLLISION)
        {
            if (w->ground_coll && w->ground_coll->flags & COLLHF_MOVING)
                on_bridge = true;
            S_vector rel = w->world_pos - world_pos;
            S_vector vw = velocity - angular_velocity.Cross(rel);
            w->ground_velocity = w->ground_normal.Cross(vw.Cross(w->ground_normal));
            if (w->flags & WHEELF_STEERED)
            {
                S_vector axis = w->parent->GetMatrix()(2);
                axis.NormalizeWheelAxis();
                wheel_vector = axis;
                // The steered wheel calls Cross twice at 0x4e8787 and 0x4e878e.
#pragma inline_depth(0)
                w->roll_dir = model_up.Cross(wheel_vector).Cross(w->ground_normal);
            }
            else
                w->roll_dir = model_right.Cross(w->ground_normal);
#pragma inline_depth()
        }
        else
        {
            S_vector air = w->world_pos - world_pos;
#pragma inline_depth(0)
            wheel_vector = velocity - angular_velocity.Cross(air);
            w->ground_velocity = model_up.Cross(wheel_vector.Cross(model_up));
            if (w->flags & WHEELF_STEERED)
                w->roll_dir = w->parent->GetWorldDir();
            else
                w->roll_dir = model_dir;
#pragma inline_depth()
        }
        if (w->bend_angle > 0.0f)
        {
            S_quat q;
            q.Make(model_up, cosf(w->roll_angle) * w->bend_angle);
            w->roll_dir *= q.RotationMatrix();
        }
        w->roll_dir.Normalize();
#pragma inline_depth(0)
        if (w->roll_dir.Dot(w->ground_velocity) < 0.0f)
            w->flags &= ~WHEELF_ROLLING_FORWARD;
        else
            w->flags |= WHEELF_ROLLING_FORWARD;
        if (w->flags & WHEELF_COLLISION)
            result += w->roll_dir;
        }
        w->flags &= ~WHEELF_RESTING;
    }
    if (count)
    {
        velocity += dvel_sum;
        angular_velocity += dang_sum;
    }
#pragma inline_depth()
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

// The other body's inverse mass and both rotational terms of the two-body impulse denominator.
// Keep the original accumulation order at 0x4e9949. Separate dot products change rounding at the 1e-6 clamp.
// A single return expression for the X terms lets VC6 consume t2.x without duplicating it on the x87 stack.
static __forceinline float ContactAngularTerms(const S_vector &normal, const S_vector &t1, const S_vector &t2, float m1)
{
    float den = 1.0f / m1;
    den += normal.z * t2.z;
    den += normal.y * t2.y;
    den += normal.z * t1.z;
    den += normal.y * t1.y;
    return den + (normal.x * t2.x) + (normal.x * t1.x);
}

// The friction paths share the Z and Y products before testing the material flag at 0x4ea6c0.
static inline float FrictionImpulseLength(const S_vector &v)
{
    float sq = v.z * v.z + v.y * v.y;
    sq += v.x * v.x;
    if (IsMrgZeroLess(sq))
        return 0.0f;
    if (fabs(sq - 1.0f) < MRG_ZERO)
        return 1.0f;
    return (float)sqrt(sq);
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
    S_vector pos;
    uint head_index;
    bool result = false;
    S_SORT s;
    static std::vector<S_SORT> sorted_heads;
    static std::vector<S_SORT> sorted_emitors;
    S_matrix tm = model_frame->GetMatrix();
    for (uint i = heads->size(); i--;)
    {
        S_COLBODY_HEAD &h = (*heads)[i];
        h.start_pos = h.pos * start_matrix;
        h.track = h.pos * tm;
        h.track -= h.start_pos;
    }
    S_vector v = velocity;
    v.Normalize();
    v *= 1000.0f;
    v += world_pos;
    v *= inv_model_matrix;
    sorted_heads.clear();
    for (head_index = heads->size(); head_index--;)
    {
        s.index = head_index;
        // Accumulate Z, Y, X here (0x4e8e91). A different order can move a head across a tie.
        s.dist = (v - (*heads)[head_index].pos).MagnitudeStepwiseZYX() - (*heads)[head_index].radius;
        int n = sorted_heads.size();
        int k = n;
        while (k--)
        {
            if (s.dist < sorted_heads[k].dist)
                break;
        }
        k++;
        if (k >= n)
            sorted_heads.push_back(s);
        else
            sorted_heads.insert(sorted_heads.begin() + k, s);
    }
    for (head_index = sorted_heads.size(); head_index;)
    {
        bool box_hit;
        int hit;
        hit = box_hit = false;
        S_COLBODY_HEAD *h = &(*heads)[sorted_heads[--head_index].index];
        pos = h->start_pos;
        if (special_dynamic_colls)
            gifCollision.DynSetNextCollOwnerMult(&special_coll_ptrs[0], special_coll_ptrs.size(), NULL);
        else
            gifCollision.DynSetNextCollOwner(&dyn_coll, NULL);
        if (h->is_box)
            box_hit = gifCollision.TestDBox(h->bbox, start_matrix, tm, h->track, box_pos, model_up, body_coll_flags,
                                            body_coll_flags2);
        else
            hit = gifCollision.TestSphereB(h->start_pos, h->track, h->radius, &pos, &col_resp.normal, body_coll_flags,
                                            body_coll_flags2);
        gifCollision.DynSetNextCollOwner(NULL, NULL);
        if (!hit && !box_hit)
            continue;
        {
            // BodyCollision calls the range erase at 0x4e90f7, as it does for the list of heads.
            std::vector<S_SORT>::iterator first = sorted_emitors.begin();
            std::vector<S_SORT>::iterator last = sorted_emitors.end();
#pragma inline_depth(0)
            sorted_emitors.erase(first, last);
#pragma inline_depth()
        }
        uint emitter_index;
        for (emitter_index = h->emitors.size(); emitter_index--;)
        {
            s.index = emitter_index;
            // The order of the squares at 0x4e9169 can break ties in the emitter sort.
            s.dist = (v - h->emitors[emitter_index].pos).MagnitudeXZY() - h->emitors[emitter_index].radius;
            int n = sorted_emitors.size();
            int k = n;
            while (k--)
            {
                if (s.dist < sorted_emitors[k].dist)
                    break;
            }
            k++;
            if (k >= n)
                sorted_emitors.push_back(s);
            else
                sorted_emitors.insert(sorted_emitors.begin() + k, s);
        }
        for (emitter_index = h->emitors.size(); emitter_index--;)
        {
            S_COLBODY_EMITOR *em = &h->emitors[sorted_emitors[emitter_index].index];
            em->start_pos = em->pos * start_matrix;
            em->track = em->pos * tm;
            em->track -= em->start_pos;
            if (special_dynamic_colls)
                gifCollision.DynSetNextCollOwnerMult(&special_coll_ptrs[0], special_coll_ptrs.size(), NULL);
            else
                gifCollision.DynSetNextCollOwner(&dyn_coll, NULL);
            g_collision_header *obj = (g_collision_header *)gifCollision.TestSphereB(
                em->start_pos, em->track, em->radius, &pos, &col_resp.normal, body_coll_flags, body_coll_flags2);
            gifCollision.DynSetNextCollOwner(NULL, NULL);
            if (callback_CFB && obj)
                obj = (g_collision_header *)callback_CFB(callback_context, obj, pos, col_resp.normal);
            if (obj)
            {
                if (obj->flags & COLLHF_MOVING)
                    on_bridge = true;
                uint material = obj->material;
                if (obj->flags & COLLHF_DYNAMIC)
                    col_resp.owner = obj->owner;
                else
                    col_resp.owner = NULL;
                const float neg_radius = -em->radius;
                S_vector stop = pos;
                pos = em->start_pos + col_resp.normal * neg_radius;
                S_vector r;
                r = pos - world_pos;
                S_vector pvel = velocity - angular_velocity.Cross(r);
                if (pvel.Dot(col_resp.normal) < 0.0f)
                {
                    bool deform = true;
                    bool af = false;
                    S_vector push(0.0f, 0.0f, 0.0f);
                    S_vector w = stop - col_resp.normal * em->radius;
                    S_vector cc;
                    float den;
                    float depth = em->radius - PlaneDistance(col_resp.normal, em->start_pos, w);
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
                        cc *= inv_model_rot_matrix;
                        cc *= inv_inertia;
                        cc *= model_rot_matrix;
                        S_vector t1 = cc.Cross(r);
                        S_vector t2 = ov1.Cross(rv1);
                        den = ContactAngularTerms(col_resp.normal, t1, t2, m1) + 1.0f / mass;
                        if (fabs(den) < 1e-6f)
                            den = 1e-6f;
                        S_vector imp;
                        imp = col_resp.normal * (vn / den);
                        callback_CC(callback_context, obj, stop, imp, col_resp.normal, mass);
                        imp *= f2;
                        velocity += imp * (1.0f / mass);
                        cc = r.Cross(imp);
                        cc *= inv_model_rot_matrix;
                        cc *= inv_inertia;
                        cc *= model_rot_matrix;
                        angular_velocity -= cc;
                        float mag = imp.MagnitudeStepwiseXZY();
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
                            CrashSnd(mag, drive_wheel_grounded);
                        if (ok)
                        {
                            if (push.Magnitude2XZY() > actor_push.Dot(actor_push))
                                actor_push = push;
                        }
                    }
                    else
                    {
                        const double normal_speed = pvel.Dot(col_resp.normal);
                        float vn = (float)normal_speed *
                                   (-(own_body_material ? body_bounce : v_materials[s_material_conv_tbl[material]].bounce));
                        cc = r.Cross(col_resp.normal);
                        cc *= inv_model_rot_matrix;
                        cc *= inv_inertia;
                        cc *= model_rot_matrix;
                        S_vector t1 = cc.Cross(r);
                        den = 1.0f / mass + col_resp.normal.Dot(t1);
                        if (fabs(den) < 1e-6f)
                            den = 1e-6f;
                        S_vector imp;
                        imp = col_resp.normal * (vn / den);
                        velocity += imp * (1.0f / mass);
                        cc = r.Cross(imp);
                        cc *= inv_model_rot_matrix;
                        cc *= inv_inertia;
                        cc *= model_rot_matrix;
                        angular_velocity -= cc;
                        float mag = imp.MagnitudeStepwiseZYX();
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
                            CrashSnd(mag, drive_wheel_grounded);
                        if (mag / mass > 5.0f || speed > 2.0f)
                        {
                            em->particle_timer += time;
                            if (UpdateBodyParticles(em->particle_timer, &pos, material))
                                em->particle_timer = 0;
                        }
                        if (push.Magnitude2XZY() > level_push.Dot(level_push))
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
                        tang.NormalizeTangent();
                        tang = tang.Cross(col_resp.normal).Cross(col_resp.normal);
                        tang.NormalizeTangent();
                        // Apply the material coefficient before scaling by the sine of the incidence angle.
                        if (own_body_material)
                        {
                            tang *= FrictionImpulseLength(imp) * body_friction;
                        }
                        else
                        {
                            tang *= FrictionImpulseLength(imp) * v_materials[s_material_conv_tbl[material]].friction;
                        }
                        float sn = (float)sin(pvel.AngleTo(col_resp.normal));
                        S_vector g = sn * tang;
                        velocity += g * (1.0f / mass);
                        S_vector angular_delta = g.Cross(r);
                        cc = angular_delta;
                        cc *= inv_model_rot_matrix;
                        cc *= inv_inertia;
                        cc *= model_rot_matrix;
                        angular_delta = cc;
                        angular_velocity += angular_delta;
                    }
                    result = true;
                }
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
