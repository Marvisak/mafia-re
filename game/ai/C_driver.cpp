// The cars' AI drivers (PS2 C_driver.cpp; the PC's file is the one at 0x43bd90-0x4435ac, docs/game-files.md): PS2's
// functions in PS2's order, the constructor first, then the path's templates (C_driver.h).

#include "ai/C_driver.h"
#include "ai/road_web.h"
#include "collision/g_c_glob.h"
#include "collision/g_colls.h"
#include "mission/game.h"
#include "ui/racing.h"
#include "vehicles/C_car.h"

#include <math.h>

// PS2's, which the chases' AddCarHunt, AddCarMoveTo and SaveGameLoad, the traffic and the races call through new: the
// members' defaults, by value as VC6 groups them (PS2's constructor sets them in its own order)
// FUNCTION: GAME 0x43bd90
C_driver::C_driver()
{
    car = NULL;
    least_brake_share = 0.4f;
    brake_share = 0.7f;
    last_look_ahead.Zero();
    speed_limit = 17.0f;
    speed_factor = 1.0f;
    speed_factor_time = 0.0f;
    speed_factor_period = 5000.0f;
    unknown_19c = 0;
    flags = 0;
    unknown_1d8 = 0;
    unknown_1c4 = 0;
    steer = 0.0f;
    stopped_time = 0;
    flash_time = 0;
    flash_index = 0;
    signals = 0;
    unknown_1fc = NULL;
    unknown_200 = NULL;
    chased = NULL;
    mode = 0;
    clear_time = 2000;
    brake_path = 0.0f;
    follow_path = true;
    end_speed = 0.0f;
    lane_change_distance = 30.0f;
    blocking_car = NULL;
    unknown_1a4 = NULL;
    drive_time = 1;
    moving_time = 0;
    power_factor = 1.0f;
    unknown_7c = 1.0f;
    unknown_80 = 1.0f;
    stop_node = -1;
    road_speeds = false;
}

// FUNCTION: GAME 0x43bee0
C_driver::~C_driver()
{
    path.clear();
}

// Each node's turn_radius from next_node on, the radius of the turn into the next node: tan of half the angle between
// the legs times the shorter leg (at most the node's reach_radius), 999999 where the path goes on straight or at its
// last node (PS2 name; the parameters are unused, FillStartValues passes 0, 0)
// FUNCTION: GAME 0x43bf70
void C_driver::ComputeRadius(int from, int to)
{
    S_vector dir = car->dir;
    uint i;
    for (i = next_node; i < path.size() - 1; i++)
    {
        S_vector v = path[i].pos[path[i].cur_lane] - path[i + 1].pos[path[i + 1].cur_lane];
        float len = v.Magnitude();
        if (len > path[i].reach_radius)
            len = path[i].reach_radius;
        float angle = v.AngleTo(dir);
        if (angle < 3.05f)
        {
            if (angle < 1.57f && mode == 1)
                angle = 1.57f;
            if (angle < 0.034f)
                angle = 0.034f;
            path[i].turn_radius = (float)tan(angle * 0.5f - 0.0001f) * len;
        }
        else
            path[i].turn_radius = 999999.0f;
        dir = -v;
    }
    path[i].turn_radius = 999999.0f;
}

// The driver's state back to a path's start: the previous position the path's first node's, the car's indicators and
// lights off, its blink times drawn again (PS2 name), which the traffic calls
// FUNCTION: GAME 0x43c180
void C_driver::Reset()
{
    if (path.size())
        prev_pos = path[0].pos[path[0].cur_lane];
    else
        prev_pos.Zero();
    lane_change_distance = 30.0f;
    car->unknown_217e = false;
    unknown_19c = 0;
    flags = 0;
    unknown_1d8 = 0;
    car->SetIndicatorAuto(false);
    car->SetLightUnknown800(false);
    car->SetLightUnknown8000(true);
    car->SetLightUnknown100(false);
    car->SetIndicatorL(false);
    car->SetIndicatorR(false);
    float rb = rand() * (1.0f / RAND_MAX);
    float b = rb * 0.4f + 0.2f;
    float ra = rand() * (1.0f / RAND_MAX);
    car->SetBlinkTimes(ra * 0.4f + 0.3f, b);
    signals = 0;
    brake_path = 0.0f;
    end_speed = 0.0f;
    drive_time = 1;
    moving_time = 0;
    power_factor = 1.0f;
    unknown_7c = 1.0f;
    unknown_80 = 1.0f;
    road_speeds = false;
}

// The car it drives (PS2 name), which the chases call after new: the probes' spheres from the vehicle's size and pivot,
// the first gear
// FUNCTION: GAME 0x43c350
void C_driver::SetCar(C_car *car)
{
    this->car = car;
    probe_radius = car->GetVehicleSize(false).x;
    if (car->GetVehicleSize(false).y < probe_radius)
        probe_radius = car->GetVehicleSize(false).y;
    if (car->GetVehicleSize(false).z < probe_radius)
        probe_radius = car->GetVehicleSize(false).z;
    probe_radius *= 0.7f;
    front_probe = S_vector(car->GetVehicleSize(false).x * 0.5f, car->GetVehicleSize(false).y * 0.5f,
        car->GetVehicleSize(false).z - probe_radius);
    rear_probe = S_vector(car->GetVehicleSize(false).x * 0.5f, car->GetVehicleSize(false).y * 0.5f, probe_radius);
    front_probe -= car->GetVehiclePivotPos(false);
    rear_probe -= car->GetVehiclePivotPos(false);
    car->SetGear(1);
    stop_node = -1;
}

// The semaphores' lights in each of their ten phases (the name is ours), as C_shvestky.cpp's semaphore_colors
// GLOBAL: GAME 0x623bbc
static const int semaphore_colors[10] = {
    SEMAPHORE_RED, SEMAPHORE_RED, SEMAPHORE_RED, SEMAPHORE_RED, SEMAPHORE_RED,
    SEMAPHORE_GREEN, SEMAPHORE_GREEN, SEMAPHORE_GREEN, SEMAPHORE_GREEN,
    SEMAPHORE_ORANGE,
};

// The driver's tick (PS2 name; time in ms): false for no path or none left. With DRIVER19C_UNKNOWN_10 it backs in
// reverse to the node it inserted; otherwise by mode, the traffic's driving (0, with the semaphores, the lane changes
// and the signals), the chases' (1) or the races' (2), each the same helpers in turn: where the path goes, how fast it
// may, what is in the way, then the steering. Then the vehicle's inputs, the lights and the horn
// FUNCTION: GAME 0x43c4f0
bool C_driver::Tick(uint time)
{
    car->unknown_3c = false;
    num_nodes = path.size();
    if (num_nodes < 1 || next_node >= num_nodes || !car)
        return false;
    drive_time += time;
    bool moved = false;                 // the car went on along its path (PS2's too; the name is ours)
    car->SetHandbrake(false);
    unknown_1c4 = 0;
    tolerance_node = 0;
    throttle = 1.0f;
    brake = 0.0f;
    flags &= DRIVER_FLAGS_UNKNOWN_10000000 | DRIVER_FLAGS_UNKNOWN_2;
    if (unknown_19c & DRIVER19C_UNKNOWN_10)
    {
        FillStartValues(time, false);
        NevimJakToNazvat();
        if (car->mass * 2.0f > grip)
            return true;
        car->auto_gearing = false;
        car->SetGear(-1);
        if (car->gear != -1)
        {
            throttle = 0.0f;
            brake = 1.0f;
        }
        if (mode == 0)
            max_speed = end_speed;
        UtekloPraseZase();
        speed_limit = 3.0f;
        steer = 0.0f;
        bool negative = false;
        if (to_target.Magnitude() > 0.2f)
        {
            steer_dir = to_target.Cross(up).Cross(up);
            steer = steer_dir.AngleTo(forward);
            if (steer > car->GetSteerMax())
                steer = car->GetSteerMax();
            if (side.Dot(to_target) < 0.0f)
                negative = true;
        }
        if (negative)
            steer = (-1.0f / car->GetSteerMax()) * steer;
        else
            steer = steer / car->GetSteerMax();
        if (mode == 1)
        {
            if (next_node > inserted_node || (car->unknown_2215 && car->gear == -1))
            {
                unknown_19c &= ~DRIVER19C_UNKNOWN_10;
                next_node = inserted_node;
                path.erase(path.begin() + inserted_node);
            }
        }
        if (mode == 2)
        {
            if (next_node > inserted_node || (car->unknown_2217 && car->gear == -1))
            {
                unknown_19c &= ~DRIVER19C_UNKNOWN_10;
                next_node = inserted_node;
                path.erase(path.begin() + inserted_node);
            }
        }
        moved = true;
    }
    else
    {
        switch (mode)
        {
        case 0:
        {
            unknown_1fc = unknown_200 = (C_actor *)1;
            if (unknown_19c & DRIVER19C_UNKNOWN_8)
            {
                if (unknown_1d8 & DRIVER1D8_UNKNOWN_2)
                {
                    if (!(flags & DRIVER_FLAGS_UNKNOWN_2) && car->speed < 0.4f)
                    {
                        car->SetEngineOn(false, false);
                        car->SetIndicatorAuto(true);
                        car->SetLightUnknown20(false);
                        car->SetLightUnknown10(false);
                        car->SetIndicatorL(false);
                        car->SetLightUnknown800(true);
                        car->auto_gearing = true;
                        car->SetSpeedLimit(1000.0f);
                        car->SetAnalogInputs(false, false, false, false);
                        car->horn = false;
                    }
                    if (!(flags & DRIVER_FLAGS_UNKNOWN_2) && !(car->speed < 0.1f))
                    {
                        throttle = 0.0f;
                    }
                    else
                    {
                        flags |= DRIVER_FLAGS_UNKNOWN_2;
                        return true;
                    }
                }
                else
                {
                    car->SetLightUnknown800(true);
                    unknown_19c &= ~DRIVER19C_UNKNOWN_8;
                }
            }
            car->SetLight(false);
            car->SetLightUnknown800(false);
            unknown_19c &= ~DRIVER19C_UNKNOWN_10000;
            FillStartValues(time, true);
            OptimizeNextCheckpoints();
            NevimJakToNazvat();
            if (car->mass * 2.0f > grip)
                return true;
            TakNaCemToUbrzdim();
            LastRouteInBrakePathPlusToleranciaLaskaASvoboda(15.0f);
            MinSOld(time * 0.001f);
            LastRouteInBrakePath();
            MinV();
            if (unknown_38 <= brake_distance)
            {
                S_car_node &node = path[next_node];
                if ((node.semaphore_phase && !(semaphore_colors[*node.semaphore_phase] & SEMAPHORE_GREEN)) ||
                    (node.unknown_58 && !(unknown_19c & (DRIVER19C_SIGNAL_LEFT | DRIVER19C_SIGNAL_RIGHT)) &&
                     *node.unknown_58 > 0) ||
                    (node.unknown_5c && (unknown_19c & (DRIVER19C_SIGNAL_LEFT | DRIVER19C_SIGNAL_RIGHT)) &&
                     *node.unknown_5c > 0) ||
                    stop_node == next_node)
                    max_speed = 0.0f;
                to_target.Normalize();
                to_target.x *= brake_distance;
                to_target.y *= brake_distance;
                to_target.z *= brake_distance;
            }
            PathCorrection();
            flags &= ~DRIVER_FLAGS_UNKNOWN_1000;
            PrejezdZPruhuDoPruhuAParkovani();
            PredvidaciKoulePripPrejezduMeziPruhy();
            PredvidaciKolize(car->speed * 6.0f);
            float dist = (car_pos - target_pos).Magnitude();
            if (!(signals & (DRIVER_SIGNAL_LEFT | DRIVER_SIGNAL_RIGHT)) &&
                (unknown_19c & (DRIVER19C_SIGNAL_LEFT | DRIVER19C_SIGNAL_RIGHT)) && dist < 30.0f &&
                !(path[next_node + 1].road_node & NEARNODE_FLAG))
            {
                if (unknown_19c & DRIVER19C_SIGNAL_LEFT)
                    signals |= DRIVER_SIGNAL_LEFT;
                else if (unknown_19c & DRIVER19C_SIGNAL_RIGHT)
                    signals |= DRIVER_SIGNAL_RIGHT;
            }
            if (!(signals & DRIVER_SIGNAL_FLASH) && (unknown_19c & DRIVER19C_ONCOMING))
            {
                signals |= DRIVER_SIGNAL_FLASH;
                lights_flash.count = 0;
                int n = rand() % 5 + 2;
                for (int i = 0; i < n; i++)
                {
                    lights_flash.on[i] = rand() % 150 + 100;
                    lights_flash.off[i] = rand() % 150 + 100;
                    lights_flash.count++;
                }
                lights_flash.limit = rand() % 4000 + 1000;
                flash_time = 0;
                flash_index = 0;
            }
            if (!(signals & DRIVER_SIGNAL_HORN) && (unknown_19c & DRIVER19C_ONCOMING))
            {
                signals |= DRIVER_SIGNAL_HORN;
                horn_flash.count = 0;
                int n = rand() % 3 + 2;
                for (int i = 0; i < n; i++)
                {
                    horn_flash.on[i] = rand() % 300 + 100;
                    horn_flash.off[i] = rand() % 300 + 100;
                    horn_flash.count++;
                }
                horn_flash.limit = rand() % 4000 + 1000;
                horn_time = 0;
                horn_index = 0;
            }
            if ((unknown_1d8 & DRIVER1D8_UNKNOWN_2) && (unknown_19c & DRIVER19C_UNKNOWN_2))
            {
                if (max_speed > 4.0f)
                    max_speed = 4.0f;
                if (speed_limit > 4.0f)
                    speed_limit = 4.0f;
            }
            SnizRychlostVzatacce();
            if (unknown_19c & DRIVER19C_UNKNOWN_8)
            {
                to_target.x = 0.0f;
                to_target.y = 0.0f;
                to_target.z = 0.0f;
                max_speed = 0.0f;
            }
            if (next_node >= num_nodes - 1 && max_speed > end_speed)
                max_speed = end_speed;
            UtekloPraseZase();
            if (car->speed < 0.3f)
                brake = 0.0f;
            if (car->speed < 2.0f && brake > 0.0f && car->gear > 0)
                car->auto_gearing = false;
            else
                car->auto_gearing = true;
            Zatoc();
            clear_time += time;
            if (gifCollision.TestLineHStatic(car_pos, to_target, NULL, NULL, 0))
                clear_time = 0;
            if (unknown_19c & DRIVER19C_ONCOMING)
                drive_time = blocking_car->type != ACTOR_PLAYER ? -1500 : -3000;
            break;
        }
        case 1:
        {
            car->SetLightUnknown800(false);
            if (unknown_19c & DRIVER19C_UNKNOWN_1)
                FillStartValues(time, false);
            else
                FillStartValues(time, true);
            unknown_19c &= ~DRIVER19C_UNKNOWN_10000;
            if (unknown_19c & DRIVER19C_UNKNOWN_1)
            {
                speed_limit = 3.0f;
                steer = 0.0f;
                steer_dir = to_target.Cross(up).Cross(up);
                steer = steer_dir.AngleTo(forward);
                if (steer > car->steer_max)
                    steer = car->steer_max;
                if (to_target.Dot(side) < 0.0f)
                    steer = steer / car->steer_max;
                else
                    steer = -1.0f / car->steer_max * steer;
                car->auto_gearing = false;
                car->SetGear(-1);
                throttle = 1.0f;
                if (car->gear != -1)
                    throttle = 0.0f;
                brake = 0.0f;
                if (forward.AngleTo(to_target) < 0.34f && car->gear == -1 || car->unknown_2215)
                    unknown_19c &= ~DRIVER19C_UNKNOWN_1;
                moved = true;
            }
            else
            {
                if (!(flags & DRIVER_FLAGS_UNKNOWN_10000000))
                    OptimizeNextCheckpoints();
                NevimJakToNazvat();
                if (car->mass * 2.0f > grip)
                    return true;
                TakNaCemToUbrzdim();
                LastRouteInBrakePathPlusToleranciaLaskaASvoboda(15.0f);
                MinSOld(time * 0.001f);
                LastRouteInBrakePath();
                MinV();
                max_speed *= 1.5f;
                if (brake_path > 30.0f)
                    brake_path = 30.0f;
                float brake_dist = LastRouteInBrakePath();
                if (!(flags & DRIVER_FLAGS_UNKNOWN_10000000))
                {
                    if (brake_node > next_node)
                    {
                        if (follow_path)
                        {
                            if (brake_node != 0 && brake_node < num_nodes)
                            {
                                float t = (brake_dist - brake_path) /
                                    path[brake_node].distance[path[brake_node].cur_lane];
                                if (t > 1.0f)
                                    t = 1.0f;
                                target_pos = path[brake_node].pos[path[brake_node].cur_lane]
                                    + (path[brake_node - 1].pos[path[brake_node - 1].cur_lane]
                                        - path[brake_node].pos[path[brake_node].cur_lane]) * t;
                            }
                            else
                            {
                                target_pos = path[brake_node].pos[path[brake_node].cur_lane];
                            }
                            goto set_direction;
                        }
                    }
                    else if (follow_path && brake_dist > 30.0f && brake_node != 0)
                    {
                        {
                            float half = brake_dist * 0.5f;
                            target_pos = path[brake_node - 1].pos[path[brake_node - 1].cur_lane]
                                - path[brake_node].pos[path[brake_node].cur_lane];
                            target_pos.Normalize();
                            target_pos *= half;
                            target_pos += path[brake_node].pos[path[brake_node].cur_lane];
                        }
                    set_direction:
                        to_target = target_pos - car_pos;
                    }
                }
                flags &= ~DRIVER_FLAGS_UNKNOWN_1000;
                PredvidaciKolize(car->speed * 6.0f);
                if (SnizRychlostVzatacce() && car->speed > 2.0f && (float)clear_time > 1000.0f)
                    car->SetHandbrake(true);
                if (next_node >= num_nodes - 1 && max_speed > end_speed)
                    max_speed = end_speed;
                UtekloPraseZase();
                if (car->speed < 2.0f && brake > 0.0f && car->gear > 0)
                    car->auto_gearing = false;
                else
                    car->auto_gearing = true;
                Zatoc();
                clear_time += time;
                const S_vector &size = car->GetVehicleSize(false);
                S_vector d = side * size.x * 0.5f;
                if (car->steer < 0.0f)
                    d = -d;
                S_vector pos, nrm;
                if (gifCollision.TestLineHStatic(d + car_pos, to_target, NULL, &nrm, 0) && fabs(nrm.y) < 0.5)
                {
                    clear_time = 0;
                    if (car->speed > 10.0f)
                        brake = 1.0f;
                }
                if (flags & DRIVER_FLAGS_UNKNOWN_10000000)
                {
                    moved = true;
                    if (next_node > inserted_node)
                    {
                        next_node = inserted_node;
                        path.erase(path.begin() + inserted_node);
                        flags &= ~DRIVER_FLAGS_UNKNOWN_10000000;
                    }
                }
                if (car->unknown_2214 && car->speed < 2.0f &&
                    !(unknown_19c & (DRIVER19C_UNKNOWN_1 | DRIVER19C_UNKNOWN_10)) && car->gear > 0)
                {
                    if (flags & DRIVER_FLAGS_UNKNOWN_10000000)
                    {
                        path.erase(path.begin() + next_node);
                        flags &= ~DRIVER_FLAGS_UNKNOWN_10000000;
                        break;
                    }
                    S_vector wp = front_probe * car->frame->GetMatrix();
                    if (forward.AngleTo(to_target) > 0.5f)
                    {
                        if (gifCollision.TestSphereB(wp, forward, probe_radius, &pos, &nrm,
                                DYNCOLLF_LOWER | DYNCOLLF_UPPER, 0))
                            unknown_19c |= DRIVER19C_UNKNOWN_1;
                    }
                    else
                    {
                        S_vector from = wp - side * 3.0f;
                        if (gifCollision.TestSphereB(from, forward * 2.0f, probe_radius, &pos, &nrm,
                                DYNCOLLF_LOWER | DYNCOLLF_UPPER, 0))
                        {
                            from = wp + side * 3.0f;
                            if (gifCollision.TestSphereB(from, forward * 2.0f, probe_radius, &pos, &nrm,
                                    DYNCOLLF_LOWER | DYNCOLLF_UPPER, 0))
                                goto case1_end;
                        }
                        if (gifCollision.TestLineV(S_vector(from.x, from.y + 4.0f, from.z),
                                S_vector(0.0f, -10.0f, 0.0f),
                                &pos, &nrm, COLF_ALL, 0))
                            from = S_vector(pos.x, pos.y + 0.3f, pos.z);
                        S_car_node node;
                        memset(&node, 0, sizeof(node));
                        node.pos[0] = from;
                        node.cur_lane = 0;
                        node.num_lanes = 1;
                        node.num_type2 = 1;
                        node.speed = 100.0f;
                        node.reach_radius = 1.0f;
                        node.unknown_54 = true;
                        path.insert(path.begin() + next_node, node);
                        memset(&node, 0, sizeof(node));
                        S_vector from3 = car->GetAIPos(false) - forward * 3.5f;
                        from3.y = car->world_pos.y;
                        if (gifCollision.TestLineV(from3, S_vector(0.0f, -5.0f, 0.0f), &node.pos[0], &nrm, COLF_ALL, 0))
                        {
                            node.pos[0].y += 0.5f;
                        }
                        else
                        {
                            node.pos[0] = car->GetAIPos(false) - forward * 3.5f;
                            node.pos[0].y = car->world_pos.y;
                        }
                        node.cur_lane = 0;
                        node.num_lanes = 1;
                        node.num_type2 = 1;
                        node.speed = 10.0f;
                        node.reach_radius = 1.0f;
                        node.unknown_54 = true;
                        node.distance[0] = (path[prev_node].pos[path[prev_node].cur_lane] - node.pos[0]).Magnitude();
                        path.insert(path.begin() + next_node, node);
                        path[next_node + 1].distance[0]
                            = (path[next_node + 1].pos[path[next_node + 1].cur_lane] - node.pos[0]).Magnitude();
                        inserted_node = next_node;
                        unknown_19c |= DRIVER19C_UNKNOWN_10;
                        flags |= DRIVER_FLAGS_UNKNOWN_10000000;
                    }
                }
            case1_end:
                if (unknown_19c & DRIVER19C_ONCOMING)
                    moved = true;
            }
            break;
        }
        case 2:
        {
            car->unknown_40 = 0.3f;
            car->unknown_20d8 = car->rendered ? unknown_7c : unknown_80;
            car->SetLightUnknown800(false);
            FillStartValues(time, (unknown_19c & DRIVER19C_UNKNOWN_1) ? false : true);
            unknown_19c &= ~DRIVER19C_UNKNOWN_10000;
            if (unknown_19c & DRIVER19C_UNKNOWN_1)
            {
                speed_limit = 3.0f;
                steer = 0.0f;
                steer_dir = to_target.Cross(up).Cross(up);
                steer = steer_dir.AngleTo(forward);
                if (steer > car->steer_max)
                    steer = car->steer_max;
                if (to_target.Dot(side) < 0.0f)
                    steer = steer / car->steer_max;
                else
                    steer = -1.0f / car->steer_max * steer;
                car->auto_gearing = false;
                car->SetGear(-1);
                throttle = 1.0f;
                if (car->gear != -1)
                    throttle = 0.0f;
                brake = 0.0f;
                if (forward.AngleTo(to_target) < 0.34f && car->gear == -1 || car->unknown_2215)
                    unknown_19c &= ~DRIVER19C_UNKNOWN_1;
                moved = true;
            }
            else
            {
                if (!(flags & DRIVER_FLAGS_UNKNOWN_10000000))
                    OptimizeNextCheckpoints();
                NevimJakToNazvat();
                if (car->mass * 2.0f > grip)
                    return true;
                TakNaCemToUbrzdim();
                LastRouteInBrakePathPlusToleranciaLaskaASvoboda(15.0f);
                MinSOld(time * 0.001f);
                LastRouteInBrakePath();
                MinV();
                PathCorrection();
                flags &= ~DRIVER_FLAGS_UNKNOWN_1000;
                PredvidaciKolize(car->speed * 6.0f);
                SnizRychlostVzatacce();
                if (next_node >= num_nodes - 1 && max_speed > end_speed)
                    max_speed = end_speed;
                UtekloPraseZase();
                if (car->speed < 2.0f && brake > 0.0f && car->gear > 0)
                    car->auto_gearing = false;
                else
                    car->auto_gearing = true;
                Zatoc();
                clear_time += time;
                const S_vector &size = car->GetVehicleSize(false);
                S_vector d = side * size.x * 0.5f;
                if (car->steer < 0.0f)
                    d = -d;
                S_vector pos, nrm;
                if (gifCollision.TestLineHStatic(d + car_pos, to_target, NULL, &nrm, 0) && fabs(nrm.y) < 0.5)
                {
                    clear_time = 0;
                    if (car->speed > 10.0f)
                        brake = 1.0f;
                }
                if (flags & DRIVER_FLAGS_UNKNOWN_10000000)
                {
                    moved = true;
                    if (next_node > inserted_node)
                    {
                        next_node = inserted_node;
                        path.erase(path.begin() + inserted_node);
                        flags &= ~DRIVER_FLAGS_UNKNOWN_10000000;
                    }
                }
                if (car->unknown_2216 && car->speed < 2.0f &&
                    !(unknown_19c & (DRIVER19C_UNKNOWN_1 | DRIVER19C_UNKNOWN_10)) && car->gear > 0)
                {
                    if (flags & DRIVER_FLAGS_UNKNOWN_10000000)
                    {
                        path.erase(path.begin() + next_node);
                        flags &= ~DRIVER_FLAGS_UNKNOWN_10000000;
                        break;
                    }
                    S_vector wp = front_probe * car->frame->GetMatrix();
                    if (forward.AngleTo(to_target) > 0.5f)
                    {
                        if (gifCollision.TestSphereB(wp, forward, probe_radius, &pos, &nrm,
                                DYNCOLLF_LOWER | DYNCOLLF_UPPER, 0))
                            unknown_19c |= DRIVER19C_UNKNOWN_1;
                    }
                    else
                    {
                        S_vector from1 = wp - side * 3.0f;
                        bool hit = gifCollision.TestSphereB(from1, forward * 2.0f, probe_radius, &pos, &nrm,
                            DYNCOLLF_LOWER | DYNCOLLF_UPPER, 0) != 0;
                        if (hit)
                        {
                            S_vector from2 = wp + side * 3.0f;
                            hit = gifCollision.TestSphereB(from2, forward * 2.0f, probe_radius, &pos, &nrm,
                                DYNCOLLF_LOWER | DYNCOLLF_UPPER, 0) != 0;
                        }
                        if (!hit)
                        {
                            S_vector from(d.x, d.y + 4.0f, d.z);
                            S_vector down(0.0f, -10.0f, 0.0f);
                            if (gifCollision.TestLineV(from, down, &pos, &nrm, COLF_ALL, 0))
                                d = S_vector(pos.x, pos.y + 0.3f, pos.z);
                            S_car_node node;
                            memset(&node, 0, sizeof(node));
                            node.pos[0] = d;
                            node.cur_lane = 0;
                            node.num_lanes = 1;
                            node.num_type2 = 1;
                            node.speed = 100.0f;
                            node.reach_radius = 1.0f;
                            node.unknown_54 = true;
                            path.insert(path.begin() + next_node, node);
                            memset(&node, 0, sizeof(node));
                            S_vector from3 = car->GetAIPos(false) - forward * 3.5f;
                            from3.y = car->world_pos.y;
                            S_vector down2(0.0f, -5.0f, 0.0f);
                            if (gifCollision.TestLineV(from3, down2, &node.pos[0], &nrm, COLF_ALL, 0))
                            {
                                node.pos[0].y += 0.5f;
                            }
                            else
                            {
                                node.pos[0] = car->GetAIPos(false) - forward * 3.5f;
                                node.pos[0].y = car->world_pos.y;
                            }
                            node.cur_lane = 0;
                            node.num_lanes = 1;
                            node.num_type2 = 1;
                            node.speed = 10.0f;
                            node.reach_radius = 1.0f;
                            node.unknown_54 = true;
                            node.distance[0] =
                                (path[prev_node].pos[path[prev_node].cur_lane] - node.pos[0]).Magnitude();
                            path.insert(path.begin() + next_node, node);
                            path[next_node + 1].distance[0]
                                = (path[next_node + 1].pos[path[next_node + 1].cur_lane] - node.pos[0]).Magnitude();
                            inserted_node = next_node;
                            unknown_19c |= DRIVER19C_UNKNOWN_10;
                            flags |= DRIVER_FLAGS_UNKNOWN_10000000;
                        }
                    }
                }
                car->unknown_224 = 0;
                car->unknown_229 = true;
            }
            break;
        }
        }
    }
    if (moved)
        moving_time += time;
    else
        moving_time = 0;
    car->SetAnalogInputs(true, true, true, false);
    car->SetSpeedLimit(speed_limit);
    car->SetSteeringLinearity(1.0f);
    if (drive_time > 0 && car->IsCarUsable(4))
        car->SetPower(power_factor * throttle, true);
    else
        car->SetPower(0.0f, true);
    car->SetBrake(brake);
    car->SetSteer(steer);
    steer = car->steer_max * steer;
    DoLights(time, brake);
    DoSounds(time);
    return true;
}

// The tick's start values (PS2 name; first whether the car's position is taken anew): the nodes around next_node, the
// speed limit (the traffic's drawn anew every speed_factor_period ms), the turn radii, the car's forces, directions and
// position, and the target on the lane
// FUNCTION: GAME 0x43f050
void C_driver::FillStartValues(int time, bool first)
{
    prev_node = next_node - 1;
    if (next_node == 0)
        prev_node = num_nodes - 1;
    following_node = next_node + 1;
    if (following_node >= num_nodes)
        following_node = 0;
    if (mode == 0)
    {
        speed_factor_time += time;
        if (speed_factor_time > speed_factor_period)
        {
            speed_factor_time = 0.0f;
            float r = (rand() % 100) * 0.01f;
            speed_factor = r * 0.35f + 0.65f;
        }
        speed_limit = path[next_node].speed * speed_factor;
    }
    else
        speed_limit = 1000.0f;
    ComputeRadius(0, 0);
    unknown_100 = car->GetUnknown148();
    grip = car->GetUnknown144();
    brake_force = forward_force = car->GetForwardForceMax();
    if (brake_force > grip)
    {
        float limit = grip * 0.9f;
        brake_force = limit / brake_force * brake_force;
    }
    if (brake_force < 1.0f)
        brake_force = 1.0f;
    if (brake_force > unknown_100)
    {
        float limit = unknown_100 * 0.9f;
        brake_force = limit / brake_force * brake_force;
    }
    if (brake_force < 1.0f)
        brake_force = 1.0f;
    braking_force = brake_share * brake_force;
    least_brake_force = least_brake_share * brake_force;
    forward = car->dir;
    up = car->up;
    side = car->unknown_c48;
    car_pos = car->GetAIPos(first);
    if ((path[prev_node].road_node & NEARNODE_FLAG) && (path[next_node].road_node & NEARNODE_FLAG))
        target_pos = path[next_node].pos[path[prev_node].cur_lane];
    else
        target_pos = path[next_node].pos[path[next_node].cur_lane];
    to_target = target_pos - car_pos;
}

// Whether to skip the node driven to (PS2 name): one already behind the car, or (the chases, the races off their
// inserted nodes) one the car would turn back for while the one after it lies ahead
// FUNCTION: GAME 0x43f330
void C_driver::OptimizeNextCheckpoints()
{
    prev_pos = path[prev_node].pos[path[prev_node].cur_lane];
    if (!(unknown_19c & (DRIVER19C_UNKNOWN_1 | DRIVER19C_UNKNOWN_10)) && !(flags & DRIVER_FLAGS_UNKNOWN_10000000))
    {
        if (to_target.Dot(forward) < 0.0f)
        {
            if ((path[following_node].pos[path[following_node].cur_lane] - car_pos).Dot(forward) > 0.0f)
            {
                if ((path[prev_node].pos[path[prev_node].cur_lane] - car_pos).Dot(to_target) > 0.0f)
                    unknown_19c |= DRIVER19C_SKIP_NODE;
            }
        }
        if (mode == 1 || (mode == 2 && !path[next_node].unknown_54))
        {
            if (next_node < num_nodes - 1)
            {
                float angle = to_target.AngleTo(car->velocity);
                float angle2 = car->velocity.AngleTo(path[following_node].pos[path[following_node].cur_lane] - car_pos);
                if (angle > 0.7f && angle > angle2 && to_target.Square() < 900.0f)
                    unknown_19c |= DRIVER19C_SKIP_NODE;
            }
        }
    }
}

// The node driven to reached (within its reach_radius) or skipped: the car waits at a red or orange light, a full lane
// ahead or its stop_node, otherwise it goes on to the next node and draws its lane change's distance (PS2 name, "I
// don't know what to call it")
// FUNCTION: GAME 0x43f5b0
void C_driver::NevimJakToNazvat()
{
    if (to_target.Magnitude() < path[next_node].reach_radius || (unknown_19c & DRIVER19C_SKIP_NODE))
    {
        if (!(unknown_19c & DRIVER19C_SKIP_NODE) && path[next_node].semaphore_phase &&
            !(semaphore_colors[*path[next_node].semaphore_phase] & SEMAPHORE_GREEN))
            throttle = 0.0f;
        else if (!(unknown_19c & DRIVER19C_SKIP_NODE) && path[next_node].unknown_58 &&
            !(unknown_19c & (DRIVER19C_SIGNAL_LEFT | DRIVER19C_SIGNAL_RIGHT)) && *path[next_node].unknown_58 > 0)
            throttle = 0.0f;
        else if (!(unknown_19c & DRIVER19C_SKIP_NODE) && path[next_node].unknown_5c &&
            (unknown_19c & (DRIVER19C_SIGNAL_LEFT | DRIVER19C_SIGNAL_RIGHT)) && *path[next_node].unknown_5c > 0)
            throttle = 0.0f;
        else if (stop_node == next_node)
            throttle = 0.0f;
        else
        {
            if (!(path[prev_node].road_node & NEARNODE_FLAG))
            {
                unknown_19c |= DRIVER19C_UNKNOWN_10000;
                signals &= ~(DRIVER_SIGNAL_LEFT | DRIVER_SIGNAL_RIGHT);
            }
            next_node++;
            if (next_node == num_nodes)
                next_node = 0;
            prev_node = next_node - 1;
            if (next_node == 0)
                prev_node = num_nodes - 1;
            if (path[prev_node].road_node & NEARNODE_FLAG)
                target_pos = path[next_node].pos[path[prev_node].cur_lane];
            else
                target_pos = path[next_node].pos[path[next_node].cur_lane];
            to_target = target_pos - car_pos;
            if (path[next_node].cur_lane != path[prev_node].cur_lane)
            {
                float len = (path[prev_node].pos[path[next_node].cur_lane] - target_pos).Magnitude();
                lane_change_distance = (rand() % 40 + 20) * len * 0.01f;
                if (lane_change_distance < 25.0f)
                    lane_change_distance = 25.0f;
            }
            prev_pos = path[prev_node].pos[path[prev_node].cur_lane];
        }
        unknown_19c &= ~DRIVER19C_SKIP_NODE;
    }
    if (next_node + 2 >= num_nodes)
        unknown_178 = true;
}

// The braking distance at the car's speed, for its forward force and the slope (PS2 name, "what am I to brake on")
// FUNCTION: GAME 0x43f920
void C_driver::TakNaCemToUbrzdim()
{
    S_vector v = forward;
    v.y = 0.0f;
    float mass = car->mass;
    float force = (float)sin(v.AngleTo(forward)) * mass * 10.0;
    if (forward.y < 0.0f)
        force = -force;
    float a = force + braking_force;
    if (a > 0.1f)
    {
        unknown_38 = car->GetSpeed() / (a / car->GetMass());
        brake_distance = (unknown_38 * unknown_38 * (a / car->GetMass()) * 0.5f) * 1.1f;
    }
    else
        unknown_38 = brake_distance = 1e9f;
}

// The nodes within the braking distance plus tolerance (PS2 name)
// FUNCTION: GAME 0x43f9f0
void C_driver::LastRouteInBrakePathPlusToleranciaLaskaASvoboda(float tolerance)
{
    tolerance_node = prev_node;
    float len = to_target.Magnitude();
    if (len < tolerance + brake_distance)
    {
        uint i = next_node;
        if (i < num_nodes - 1)
        {
            do
            {
                len += (path[i + 1].pos[path[i + 1].cur_lane] - path[i].pos[path[i].cur_lane]).Magnitude();
                tolerance_node++;
                if (len > tolerance + brake_distance)
                    break;
                i++;
            } while (i < num_nodes - 1);
        }
    }
    if (tolerance_node < 0)
        tolerance_node = 0;
}

// brake_path follows brake_distance, 5 m per second up, 15 down (PS2 name; s the seconds)
// FUNCTION: GAME 0x43fba0
void C_driver::MinSOld(float s)
{
    if (brake_path < brake_distance)
    {
        brake_path += s * 5.0f;
        if (brake_path > brake_distance)
            brake_path = brake_distance;
    }
    else if (brake_path > brake_distance)
    {
        brake_path -= s * 15.0f;
        if (brake_path < brake_distance)
            brake_path = brake_distance;
    }
}

// The last node within brake_path (brake_node) and the path's length to it (PS2 name)
// FUNCTION: GAME 0x43fc20
float C_driver::LastRouteInBrakePath()
{
    float len = to_target.Magnitude();
    brake_node = next_node;
    if (len < brake_path)
    {
        for (uint i = next_node + 1; i < num_nodes; i++)
        {
            len += path[i].distance[path[i].cur_lane];
            brake_node = i;
            if (len > brake_path)
                break;
        }
        if (car->speed > 3.0f && brake_node >= num_nodes - 1)
            unknown_178 = true;
    }
    return len;
}

// The least speed of the nodes up to brake_node: the roads' (the traffic's) and the curves' at the car's grip (PS2
// name); the first node's alone while it is farther than brake_path
// FUNCTION: GAME 0x43fd40
void C_driver::MinV()
{
    max_speed = 1000.0f;
    float first = 1000.0f;
    if (brake_node < num_nodes - 1)
    {
        for (int i = next_node; i <= brake_node; i++)
        {
            S_car_node &node = path[i];
            if (mode && !road_speeds)
            {
                if (node.turn_radius > 4.0f)
                {
                    float v = (float)sqrt((grip * node.turn_radius) / car->mass);
                    if (mode == 2 && node.speed - v < 500.0f)
                        v = node.speed;
                    if (v < max_speed)
                        max_speed = v;
                }
                else if (max_speed > 5.0f)
                    max_speed = 5.0f;
            }
            else
            {
                if (max_speed > node.speed)
                    max_speed = node.speed;
                if (node.turn_radius > 4.0f)
                {
                    float v = (float)sqrt((grip * node.turn_radius) / car->mass);
                    if (v < max_speed)
                        max_speed = v;
                }
                else if (max_speed > 5.0f)
                    max_speed = 5.0f;
            }
            if (i == next_node)
                first = max_speed;
        }
    }
    unknown_38 = to_target.Magnitude() - path[next_node].reach_radius;
    if (unknown_38 > brake_path)
        max_speed = first;
}

// The target position kept 10 m ahead of the car on the path, or pulled back towards the previous node's position (PS2
// name)
// FUNCTION: GAME 0x43ff30
void C_driver::PathCorrection()
{
    S_vector dir;
    S_vector v;
    float dist = (car_pos - target_pos).Magnitude();
    float acc = dist;
    if (path[next_node].unknown_54 && mode == 2)
    {
        if (dist > 10.0f)
        {
            dir = prev_pos - target_pos;
            dir.Normalize();
            target_pos += dir * (dist - 10.0f);
        }
    }
    else if (mode && !(flags & DRIVER_FLAGS_UNKNOWN_10000000) && follow_path)
    {
        uint i = next_node;
        if (dist < 10.0f && i < num_nodes - 1)
        {
            do
            {
                acc += (path[i + 1].pos[path[i + 1].cur_lane] - path[i].pos[path[i].cur_lane]).Magnitude();
                if (acc >= 10.0f)
                    break;
            } while (++i < num_nodes - 1);
            if (acc >= 10.0f)
            {
                dir = path[i].pos[path[i].cur_lane] - path[i + 1].pos[path[i + 1].cur_lane];
                dir.Normalize();
                target_pos = dir * (acc - 10.0f) + path[i + 1].pos[path[i + 1].cur_lane];
            }
            else
            {
                target_pos = path[i].pos[path[i].cur_lane];
            }
        }
        else
        {
            dir = prev_pos - target_pos;
            dir.Normalize();
            target_pos += dir * (dist - 10.0f);
        }
    }
    else
    {
        v = prev_pos - target_pos;
        dir = v;
        if (dist > 11.0f && v.Square() > dist * dist)
        {
            dir.Normalize();
            target_pos = dir * (dist - 6.0f) + target_pos;
        }
    }
}

// A change of lane at the node driven to, or parking (PS2 name, "from lane to lane and parking"): the indicator, then
// the lane taken where nothing is in the way, else the car slows down or stops
// FUNCTION: GAME 0x4408b0
void C_driver::PrejezdZPruhuDoPruhuAParkovani()
{
    S_vector to_car = car_pos - path[next_node].pos[path[next_node].cur_lane];
    S_vector step = path[prev_node].pos[path[next_node].cur_lane] - path[next_node].pos[path[next_node].cur_lane];
    unknown_1a4 = NULL;
    if (path[next_node].cur_lane != path[prev_node].cur_lane && (path[next_node].road_node & NEARNODE_FLAG) &&
        next_node > 0 && lane_change_distance * lane_change_distance > to_car.Square())
    {
        if (!(signals & (DRIVER_SIGNAL_LEFT | DRIVER_SIGNAL_RIGHT)))
        {
            signals &= ~(DRIVER_SIGNAL_LEFT | DRIVER_SIGNAL_RIGHT);
            if (path[next_node].cur_lane < path[prev_node].cur_lane)
                signals |= DRIVER_SIGNAL_LEFT;
            else
                signals |= DRIVER_SIGNAL_RIGHT;
        }
        look_ahead = step;
        look_ahead.Normalize();
        if (unknown_1d8 & DRIVER1D8_UNKNOWN_2)
        {
            look_from = path[next_node].pos[path[next_node].cur_lane];
            look_ahead *= to_car.Magnitude() + 2.0f;
        }
        else
        {
            look_ahead *= (car_pos - target_pos).Magnitude() + 2.0f;
            look_from = target_pos;
        }
        if ((unknown_1d8 & DRIVER1D8_UNKNOWN_1) ||
            !car->IsPossibleCollAll(look_from, look_ahead, 0.6f, hit_pos, &unknown_1a4))
        {
            if (!blocking_car)
            {
                path[prev_node].cur_lane = path[next_node].cur_lane;
                prev_pos = path[prev_node].pos[path[prev_node].cur_lane];
                target_pos = path[next_node].pos[path[next_node].cur_lane];
                unknown_19c |= DRIVER19C_UNKNOWN_2;
                return;
            }
        }
        if (unknown_1d8 & DRIVER1D8_UNKNOWN_2)
            flags |= DRIVER_FLAGS_UNKNOWN_1;
        if (max_speed > 6.0f)
        {
            max_speed = 6.0f;
            to_target.Normalize();
            to_target *= brake_distance;
        }
        if (to_car.Square() < 225.0f)
        {
            max_speed = 0.0f;
            to_target.x = 0.0f;
            to_target.y = 0.0f;
            to_target.z = 0.0f;
            throttle = 0.0f;
        }
    }
}

// The distance of point from the line through orig along dir, -1e16 for a null dir (S_vector::DistanceToLine written
// with the calls nested: the original's calls stay out of line)
static inline float DistToLine(const S_vector &orig, const S_vector &dir, const S_vector &point)
{
    float sq = dir.Square();
    if (sq < MRG_ZERO)
        return -1e16f;
    return ((orig + dir * (dir.Dot(point - orig) / sq)) - point).Magnitude();
}

// The lane change's look ahead (PS2 name, "predicting spheres when crossing between lanes"): the point across the line
// between the lanes the car aims at, until it is within 0.6 m of it
// FUNCTION: GAME 0x440f50
void C_driver::PredvidaciKoulePripPrejezduMeziPruhy()
{
    if (unknown_19c & DRIVER19C_UNKNOWN_2)
    {
        S_vector dir = target_pos - prev_pos;
        dir.Normalize();
        float dist = fabs(DistToLine(prev_pos, dir, car->GetAIPos(false)));
        if (dist > 0.6f)
        {
            dir = S_vector(dir.z, dir.y, -dir.x);
            if (dir.Dot(car->unknown_c3c) < 0.0f)
                dir *= -1.0f;
            dir *= dist;
            dir += car->GetAIPos(false);
            car->unknown_2180 = dir;
            car->unknown_217e = true;
            if (max_speed > 10.0f)
            {
                max_speed = 10.0f;
                to_target.Normalize();
                float f = brake_distance * 0.8f;
                to_target *= f;
            }
        }
        else
        {
            car->unknown_217e = false;
            unknown_19c &= ~DRIVER19C_UNKNOWN_2;
            signals &= ~(DRIVER_SIGNAL_LEFT | DRIVER_SIGNAL_RIGHT);
            if (unknown_1d8 & DRIVER1D8_UNKNOWN_2)
                unknown_19c |= DRIVER19C_UNKNOWN_8;
        }
    }
}

// g_collision::TestSphereSphere's body (PS2 name; C_car.cpp's out-of-line copy), which the original has inline in a
// header and this function inlines
static inline float TestSphereSphereInline(const S_vector &p0, const S_vector &d0, float r0, const S_vector &p1,
    const S_vector &d1, float r1)
{
    S_vector dp = p1 - p0;
    S_vector dv = d1 - d0;
    float rr = (r0 + r1) * (r0 + r1);
    if (dp.Dot(dp) <= rr)
        return 0.0f;
    float a = dv.Dot(dv);
    if (a <= 0.0f)
        return -1.0f;
    float b = 2.0f * dv.Dot(dp);
    float disc = b * b - 4.0f * a * (dp.Dot(dp) - rr);
    if (disc < 0.0f)
        return disc;
    float s = (float)sqrt(disc);
    float inv = 1.0f / (2.0f * a);
    float t1 = (s - b) * inv;
    float t2 = (-b - s) * inv;
    if (t1 < t2)
        return t1;
    return t2;
}

// The driver's look ahead (PS2 name; time the seconds ahead): the car's direction of travel (the one it is going to, or
// the wheels' when it stands still) with the length of the look ahead, the first thing in the way along it (a race's
// opponent, else IsPossibleCollAll's actor), and where that is the car in the way (blocking_car), the path's course for
// the next seconds as a curve of spheres, tested against the blocker's own course
// FUNCTION: GAME 0x441420
void C_driver::PredvidaciKolize(float time)
{
    blocking_car = NULL;
    look_from = car_pos;
    unknown_19c &= ~(DRIVER19C_ONCOMING | DRIVER19C_BLOCKED);
    if (car->speed > 0.1f)
    {
        look_ahead = car->velocity;
        look_ahead.Normalize();
        look_ahead *= (float)fabs(time + 0.1f);
        if (car->velocity.AngleTo(car->GetDir()) > 1.57f)
            look_from = car->GetAIPos(false);
    }
    else
    {
        look_ahead = to_target;
        look_ahead.Normalize();
        look_ahead *= (float)fabs(time + 0.1f);
        if (car->gear < 0)
            look_from = car->GetAIPos(false);
    }
    if (mode == 2)
    {
        blocking_car = CRacing->TestniPredvidaciKolize(car, this);
        if (blocking_car && chased == blocking_car)
        {
            max_speed = 0;
            throttle = 0;
            flags |= DRIVER_FLAGS_UNKNOWN_1000;
        }
        return;
    }
    if (car->IsPossibleCollAll(look_from, look_ahead, 0.9f, hit_pos, (C_actor **)&blocking_car) &&
        (look_from - hit_pos).Magnitude() < brake_path + 1.0f &&
        blocking_car != unknown_1fc && blocking_car != unknown_200)
    {
        if (chased == blocking_car)
            flags |= DRIVER_FLAGS_UNKNOWN_1000;
        if (mode != 1 || chased == blocking_car)
        {
            max_speed = 0;
            throttle = 0;
        }
        to_target.Normalize();
        to_target *= (hit_pos - look_from).Magnitude();
        if (to_target.Square() < 3.0f)
            unknown_1c4 |= 0x10;
        if (blocking_car)
        {
            if (look_ahead.Dot(blocking_car->GetDir()) < 0.0f)
                unknown_19c |= DRIVER19C_ONCOMING;
            if (blocking_car->type == ACTOR_CAR && !(flags & DRIVER_FLAGS_UNKNOWN_1000))
                unknown_19c |= DRIVER19C_BLOCKED;
        }
    }
    if (blocking_car && mode != 0)
    {
        g_collision::gcol_CurveSphereStruct pt;
        curve.clear();
        pt.pos = car_pos;
        pt.t = 0.0f;
        curve.push_back(pt);
        float acc = (path[next_node].pos[path[next_node].cur_lane] - car_pos).Magnitude();
        if (acc > time)
        {
            pt.pos = car_pos + (path[next_node].pos[path[next_node].cur_lane] - car_pos) * (time / acc);
            pt.t = 1.0f;
            curve.push_back(pt);
        }
        else
        {
            uint i = next_node + 1;
            for (; i < num_nodes; i++)
            {
                const S_vector &prev = path[i - 1].pos[path[i - 1].cur_lane];
                const S_vector &cur = path[i].pos[path[i].cur_lane];
                float len = (cur - prev).Magnitude();
                float total = acc + len;
                if (!(total > time))
                {
                    acc = total;
                    pt.pos = cur;
                    pt.t = acc / time;
                    curve.push_back(pt);
                }
                else
                {
                    pt.pos = prev + (cur - prev) * ((time - acc) / len);
                    pt.t = 1.0f;
                    curve.push_back(pt);
                    break;
                }
            }
            if (i >= num_nodes)
            {
                pt.pos = path[i - 1].pos[path[i - 1].cur_lane];
                pt.t = 1.0f;
                curve.push_back(pt);
            }
        }
        S_vector vel;
        if (blocking_car->type == ACTOR_CAR)
            vel = ((C_car *)blocking_car)->velocity * 6.0f;
        else
        {
            blocking_car->GetActorSpeed(vel);
            vel *= 6.0f;
        }
        S_vector bpos = blocking_car->pos;
        float best = 1000.0f;
        if (curve.size() >= 2)
        {
            const g_collision::gcol_CurveSphereStruct *a1 = curve.begin(), *a = a1++;
            while (a1 < curve.end())
            {
                float dt = a1->t - a->t;
                S_vector seg = a1->pos - a->pos;
                float t = TestSphereSphereInline(bpos + vel * a->t, vel * dt, 0.9f, a->pos, seg, 0.9f) * dt + a->t;
                if (t >= 0.0f)
                {
                    if (t < best)
                        best = t;
                    else
                        break;
                }
                a = a1++;
            }
        }
        if (best * time > brake_path + 1.0f)
        {
            blocking_car = NULL;
            unknown_19c &= ~(DRIVER19C_ONCOMING | DRIVER19C_BLOCKED | DRIVER19C_UNKNOWN_1000);
        }
    }
    last_look_ahead = look_ahead;
    last_look_from = look_from;
}

// Slows the car down before a turn it would take too wide (PS2 name, "slow down in the turn"): true where it did
// FUNCTION: GAME 0x442300
bool C_driver::SnizRychlostVzatacce()
{
    float v = (car->GetMass() * car->GetSpeed() * car->GetSpeed()) / grip;
    if (v < car->unknown_354)
        v = car->unknown_354;
    S_vector d = target_pos - car->world_pos;
    if (d.Dot(side) > 0.0f)
        curve_point = car->world_pos + side * v;
    else
        curve_point = car->world_pos - side * v;
    if ((curve_point - target_pos).Square() < v * v)
    {
        v = (curve_point - target_pos).Magnitude() * 0.85f;
        v = (float)sqrt(grip * v / car->GetMass());
        if (car->GetSpeed() > v)
        {
            max_speed = v;
            to_target.Normalize();
            to_target *= brake_distance;
            return true;
        }
    }
    return false;
}

// The brake from the speed to lose before the target (PS2 name, "the pig ran away again")
// FUNCTION: GAME 0x4426c0
void C_driver::UtekloPraseZase()
{
    float excess = car->speed - max_speed;
    if (excess > 0.0f)
    {
        float m = braking_force / car->GetMass();
        float t = excess / m;
        float dist = car->GetSpeed() * t - t * t * m * 0.5f;
        if (to_target.Magnitude() - path[next_node].reach_radius > dist)
        {
            brake = (dist / (to_target.Magnitude() - path[next_node].reach_radius) * m) * car->mass;
            if (brake > brake_force)
                brake = brake_force;
            else if (brake < least_brake_force)
                brake = 0.0f;
            brake = brake / forward_force;
        }
        else
            brake = brake_force / forward_force;
    }
}

// The steering towards the target (PS2 name, "turn"): steer -1 to 1 of the car's steer_max, the gear back to first
// where it goes forward, the clutch and handbrake when the car skids
// FUNCTION: GAME 0x4428c0
void C_driver::Zatoc()
{
    bool back = false;
    to_target = target_pos - car_pos;
    car->SetClutch(1.0f);
    if (car->speed > 2.0f)
    {
        S_matrix m = car->GetInvModelMatrix(false);
        m(3, 2) = 0.0f;
        m(3, 1) = 0.0f;
        m(3, 0) = 0.0f;
        S_vector loc = car->angular_velocity * m;
        if (loc.y > 0.0f && steer > 0.0f || loc.y < 0.0f && steer < 0.0f)
            car->SetHandbrake(false);
        float limit = 0.7f;
        if (fabs(loc.y) > 1.5)
            limit = 0.6f;
        if (car->unknown_c3c.AngleTo(car->wheels[2]->unknown_4c) > limit)
        {
            to_target = car->velocity;
            brake = 0.0f;
            car->SetHandbrake(false);
            car->SetClutch(0.0f);
        }
    }
    if (to_target.Magnitude() > 0.2f)
    {
        S_vector t = up.Cross(to_target);
        steer_dir = t.Cross(up);
        steer = steer_dir.AngleTo(forward);
        if (steer > car->GetSteerMax())
        {
            steer = car->GetSteerMax();
            if (side.Dot(to_target) < 0.0f)
                back = true;
        }
        else
        {
            if (car->gear == -1)
                car->SetGear(1);
            if (side.Dot(to_target) < 0.0f)
                back = true;
        }
    }
    if (mode == 2 || mode == 1)
    {
        steer_dir.Normalize();
        steer_dir.x *= 20.0f;
        steer_dir.y *= 20.0f;
        steer_dir.z *= 20.0f;
        car->unknown_30 = car_pos + steer_dir;
        car->unknown_3c = true;
    }
    if (back)
        steer = -steer / car->GetSteerMax();
    else
        steer /= car->GetSteerMax();
}

// The car's lights (PS2 name; brake the brake applied): the brake lights until half a second after the brake, the
// indicators, and the main lights flashing by lights_flash
// FUNCTION: GAME 0x442e30
void C_driver::DoLights(uint time, float braking)
{
    if (!car->driver_killed)
    {
        stopped_time += time;
        if (braking > 0.0f)
        {
            stopped_time = 0;
            if (!(signals & DRIVER_SIGNAL_BRAKE))
            {
                signals |= DRIVER_SIGNAL_BRAKE;
                car->SetLightUnknown100(true);
            }
        }
        if (signals & DRIVER_SIGNAL_BRAKE && stopped_time > 500)
        {
            signals &= ~DRIVER_SIGNAL_BRAKE;
            car->SetLightUnknown100(false);
        }
        if (signals & DRIVER_SIGNAL_LEFT)
            car->SetIndicatorL(true);
        else
            car->SetIndicatorL(false);
        if (signals & DRIVER_SIGNAL_RIGHT)
            car->SetIndicatorR(true);
        else
            car->SetIndicatorR(false);
        if (signals & DRIVER_SIGNAL_FLASH)
        {
            car->unknown_217c = true;
            flash_time += time;
            if (flash_index < lights_flash.count)
            {
                if (flash_time < lights_flash.on[flash_index])
                    car->SetMainLights(true);
                else if (flash_time < lights_flash.on[flash_index] + lights_flash.off[flash_index])
                    car->SetMainLights(false);
                else
                {
                    flash_time = 0;
                    flash_index++;
                }
            }
            else if (flash_time > lights_flash.limit)
                signals &= ~DRIVER_SIGNAL_FLASH;
        }
        else
            car->unknown_217c = false;
    }
    else
        car->SetMainLights(false);
}

// The horn sounding by horn_flash (PS2 name)
// FUNCTION: GAME 0x4430e0
void C_driver::DoSounds(uint time)
{
    if (!car->driver_killed)
    {
        if (!(signals & DRIVER_SIGNAL_HORN))
            return;
        horn_time += time;
        if (horn_index < horn_flash.count)
        {
            if (horn_time < horn_flash.on[horn_index])
            {
                car->horn = true;
                return;
            }
            if (horn_time >= horn_flash.on[horn_index] + horn_flash.off[horn_index])
            {
                horn_time = 0;
                horn_index++;
                return;
            }
        }
        else
        {
            if (horn_time > horn_flash.limit)
                signals &= ~DRIVER_SIGNAL_HORN;
            return;
        }
    }
    car->horn = false;
}

// The file's initializers by their compiler names, which reccmp pairs only by name: the original's
// .CRT$XCU entries and what they call, in the table's order (tools/enames.py keeps the names current)
// SYNTHETIC: GAME 0x00405cb0
// $E39

// SYNTHETIC: GAME 0x443580
// $E39

// SYNTHETIC: GAME 0x0040df70
// $E38

// SYNTHETIC: GAME 0x0055d3c0
// $E38

// SYNTHETIC: GAME 0x4435a0
// $E38
