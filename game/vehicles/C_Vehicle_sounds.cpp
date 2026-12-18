// The vehicles' sounds (PS2 C_Vehicle_sounds.cpp; the PC's file is the one at 0x4eac70-0x4efb3c, docs/game-files.md,
// whose functions follow PS2's from InitSounds to SoundOff, then OpenSnd, SoundInit and ReleaseSounds). Each sound
// has two copies, "a" for the inside view and "b" for the outside.

#include "vehicles/C_Vehicle.h"
#include "I3D_cache.h"

// GLOBAL: GAME 0x634b00
float C_Vehicle::sound_volume = 1.0f;

// Loads the sounds of the init's names (PS2 InitSounds), the vehicle's second set, 0x92c-0x9cc, in the init's order;
// the PC has no names for the first set, 0x64c-0x6e8
// FUNCTION: GAME 0x4eac70
bool C_Vehicle::InitSounds(S_CARINIT *init)
{
    int i;

    for (i = 0; i < 2; i++)
        SoundInit(init->engine_switch_names_b[i], &engine_switch_snd_b[i], 0, 4.0f, 50.0f, 0.3f, 0.2f, false, true);
    SoundInit(init->engine_switch_names_b[2], &engine_nfs_snd_b, 0, 4.0f, 50.0f, 0.3f, 0.2f, false, true);
    SoundInit(init->engine_ai_name_b, &engine_ai_snd_b, I3DLOAD_SOUND_FREQUENCY, 4.0f, 50.0f, 0.3f, 0.2f, true, true);
    for (i = 0; i < 5; i++)
        SoundInit(init->curve_names_b[0][i], &engine_snd_1_b[i], I3DLOAD_SOUND_FREQUENCY, 4.0f, 50.0f, 0.3f, 0.2f,
                  true, true);
    for (i = 0; i < 5; i++)
        SoundInit(init->curve_names_b[1][i], &engine_snd_2_b[i], I3DLOAD_SOUND_FREQUENCY, 4.0f, 50.0f, 0.3f, 0.2f,
                  true, true);
    for (i = 0; i < 5; i++)
        SoundInit(init->curve_names_b[2][i], &engine_snd_reverse_b[i], I3DLOAD_SOUND_FREQUENCY, 4.0f, 50.0f, 0.3f,
                  0.2f, true, true);
    SoundInit(init->idle_name_b, &idle_snd_b, 0, 4.0f, 50.0f, 0.3f, 0.2f, true, true);
    if (drive_wheel_circumference > 0.01f)
        SoundInit(init->environment_name_b, &environment_snd_b, I3DLOAD_SOUND_FREQUENCY, 4.0f, 50.0f, 0.3f, 0.2f, true, false);
    SoundInit(init->sound_names_b[0], &horn_snd_b, 0, 4.0f, 50.0f, 0.3f, 0.2f, true, false);
    SoundInit(init->sound_names_b[1], &siren_snd_b, 0, 4.0f, 110.0f, 0.45f, 0.37f, true, false);
    SoundInit(init->sound_names_b[2], &handbrake_snd_b, 0, 4.0f, 50.0f, 0.3f, 0.2f, false, false);
    for (i = 0; i < 2; i++)
        SoundInit(init->sound_names_b[3 + i], &gear_snd_b[i], 0, 4.0f, 50.0f, 0.3f, 0.2f, false, false);
    SoundInit(init->sound_names_b[5], &skid_snd_b, I3DLOAD_SOUND_FREQUENCY, 4.0f, 50.0f, 0.3f, 0.2f, true, false);
    SoundInit(init->sound_names_b[6], &unknown_998, 0, 4.0f, 50.0f, 0.3f, 0.2f, true, false);
    SoundInit(init->sound_names_b[7], &wheel_snd_b, 0, 4.0f, 50.0f, 0.3f, 0.2f, false, false);
    SoundInit(init->sound_names_b[8], &tyre_break_snd_b, 0, 4.0f, 50.0f, 0.3f, 0.2f, false, false);
    i = 4;
    while (i--)
    {
        SoundInit(init->crash_1_names_b[i], &crash_snd_1_b[i], 0, 4.0f, 50.0f, 0.3f, 0.2f, false, false);
        SoundInit(init->crash_2_names_b[i], &crash_snd_2_b[i], 0, 4.0f, 50.0f, 0.3f, 0.2f, false, false);
    }
    SoundInit(init->door_names_b[0], &door_open_snd_b, 0, 4.0f, 50.0f, 0.3f, 0.2f, false, false);
    SoundInit(init->door_names_b[1], &door_close_snd_b, 0, 4.0f, 50.0f, 0.3f, 0.2f, false, false);
    // STRING: GAME 0x634cd8
    SoundInit("PNEU_PUNC.WAV", &puncture_snd_b, I3DLOAD_SOUND_FREQUENCY, 6.0f, 30.0f, 0.3f, 0.2f, true, false);
    return true;
}

// Adds the vehicle's sounds, both sets, to the sectors of v_sound_sector (PS2 name)
// FUNCTION: GAME 0x4eb110
void C_Vehicle::AddSoundsToSectors()
{
    int i;
    int k = v_sound_sector.size();

    while (k--)
    {
        for (i = 0; i < 2; i++)
        {
            if (engine_switch_snd_a[i])
                v_sound_sector[k]->AddSound(engine_switch_snd_a[i]);
        }
        if (engine_nfs_snd_a)
            v_sound_sector[k]->AddSound(engine_nfs_snd_a);
        for (i = 0; i < 5; i++)
        {
            if (engine_snd_1_a[i])
                v_sound_sector[k]->AddSound(engine_snd_1_a[i]);
        }
        for (i = 0; i < 5; i++)
        {
            if (engine_snd_2_a[i])
                v_sound_sector[k]->AddSound(engine_snd_2_a[i]);
        }
        for (i = 0; i < 5; i++)
        {
            if (engine_snd_reverse_a[i])
                v_sound_sector[k]->AddSound(engine_snd_reverse_a[i]);
        }
        if (idle_snd_a)
            v_sound_sector[k]->AddSound(idle_snd_a);
        if (environment_snd_a)
            v_sound_sector[k]->AddSound(environment_snd_a);
        if (horn_snd_a)
            v_sound_sector[k]->AddSound(horn_snd_a);
        if (siren_snd_a)
            v_sound_sector[k]->AddSound(siren_snd_a);
        if (handbrake_snd_a)
            v_sound_sector[k]->AddSound(handbrake_snd_a);
        for (i = 0; i < 2; i++)
        {
            if (gear_snd_a[i])
                v_sound_sector[k]->AddSound(gear_snd_a[i]);
        }
        if (skid_snd_a)
            v_sound_sector[k]->AddSound(skid_snd_a);
        if (unknown_6b4)
            v_sound_sector[k]->AddSound(unknown_6b4);
        if (wheel_snd_a)
            v_sound_sector[k]->AddSound(wheel_snd_a);
        if (tyre_break_snd_a)
            v_sound_sector[k]->AddSound(tyre_break_snd_a);
        i = 4;
        while (i--)
        {
            if (crash_snd_1_a[i])
                v_sound_sector[k]->AddSound(crash_snd_1_a[i]);
            if (crash_snd_2_a[i])
                v_sound_sector[k]->AddSound(crash_snd_2_a[i]);
        }
        if (door_open_snd_a)
            v_sound_sector[k]->AddSound(door_open_snd_a);
        if (door_close_snd_a)
            v_sound_sector[k]->AddSound(door_close_snd_a);
        if (puncture_snd_a)
            v_sound_sector[k]->AddSound(puncture_snd_a);
        for (i = 0; i < 2; i++)
        {
            if (engine_switch_snd_b[i])
                v_sound_sector[k]->AddSound(engine_switch_snd_b[i]);
        }
        if (engine_nfs_snd_b)
            v_sound_sector[k]->AddSound(engine_nfs_snd_b);
        if (engine_ai_snd_b)
            v_sound_sector[k]->AddSound(engine_ai_snd_b);
        for (i = 0; i < 5; i++)
        {
            if (engine_snd_1_b[i])
                v_sound_sector[k]->AddSound(engine_snd_1_b[i]);
        }
        for (i = 0; i < 5; i++)
        {
            if (engine_snd_2_b[i])
                v_sound_sector[k]->AddSound(engine_snd_2_b[i]);
        }
        for (i = 0; i < 5; i++)
        {
            if (engine_snd_reverse_b[i])
                v_sound_sector[k]->AddSound(engine_snd_reverse_b[i]);
        }
        if (idle_snd_b)
            v_sound_sector[k]->AddSound(idle_snd_b);
        if (environment_snd_b)
            v_sound_sector[k]->AddSound(environment_snd_b);
        if (horn_snd_b)
            v_sound_sector[k]->AddSound(horn_snd_b);
        if (siren_snd_b)
            v_sound_sector[k]->AddSound(siren_snd_b);
        if (handbrake_snd_b)
            v_sound_sector[k]->AddSound(handbrake_snd_b);
        for (i = 0; i < 2; i++)
        {
            if (gear_snd_b[i])
                v_sound_sector[k]->AddSound(gear_snd_b[i]);
        }
        if (skid_snd_b)
            v_sound_sector[k]->AddSound(skid_snd_b);
        if (unknown_998)
            v_sound_sector[k]->AddSound(unknown_998);
        if (wheel_snd_b)
            v_sound_sector[k]->AddSound(wheel_snd_b);
        if (tyre_break_snd_b)
            v_sound_sector[k]->AddSound(tyre_break_snd_b);
        i = 4;
        while (i--)
        {
            if (crash_snd_1_b[i])
                v_sound_sector[k]->AddSound(crash_snd_1_b[i]);
            if (crash_snd_2_b[i])
                v_sound_sector[k]->AddSound(crash_snd_2_b[i]);
        }
        if (door_open_snd_b)
            v_sound_sector[k]->AddSound(door_open_snd_b);
        if (door_close_snd_b)
            v_sound_sector[k]->AddSound(door_close_snd_b);
        if (puncture_snd_b)
            v_sound_sector[k]->AddSound(puncture_snd_b);
    }
}

// Takes them out again (PS2 name)
// FUNCTION: GAME 0x4eb5e0
void C_Vehicle::DeleteSoundsFromSectors()
{
    int i;
    int k = v_sound_sector.size();

    while (k--)
    {
        for (i = 0; i < 2; i++)
        {
            if (engine_switch_snd_a[i])
                v_sound_sector[k]->DeleteSound(engine_switch_snd_a[i]);
        }
        if (engine_nfs_snd_a)
            v_sound_sector[k]->DeleteSound(engine_nfs_snd_a);
        for (i = 0; i < 5; i++)
        {
            if (engine_snd_1_a[i])
                v_sound_sector[k]->DeleteSound(engine_snd_1_a[i]);
        }
        for (i = 0; i < 5; i++)
        {
            if (engine_snd_2_a[i])
                v_sound_sector[k]->DeleteSound(engine_snd_2_a[i]);
        }
        for (i = 0; i < 5; i++)
        {
            if (engine_snd_reverse_a[i])
                v_sound_sector[k]->DeleteSound(engine_snd_reverse_a[i]);
        }
        if (idle_snd_a)
            v_sound_sector[k]->DeleteSound(idle_snd_a);
        if (environment_snd_a)
            v_sound_sector[k]->DeleteSound(environment_snd_a);
        if (horn_snd_a)
            v_sound_sector[k]->DeleteSound(horn_snd_a);
        if (siren_snd_a)
            v_sound_sector[k]->DeleteSound(siren_snd_a);
        if (handbrake_snd_a)
            v_sound_sector[k]->DeleteSound(handbrake_snd_a);
        for (i = 0; i < 2; i++)
        {
            if (gear_snd_a[i])
                v_sound_sector[k]->DeleteSound(gear_snd_a[i]);
        }
        if (skid_snd_a)
            v_sound_sector[k]->DeleteSound(skid_snd_a);
        if (unknown_6b4)
            v_sound_sector[k]->DeleteSound(unknown_6b4);
        if (wheel_snd_a)
            v_sound_sector[k]->DeleteSound(wheel_snd_a);
        if (tyre_break_snd_a)
            v_sound_sector[k]->DeleteSound(tyre_break_snd_a);
        i = 4;
        while (i--)
        {
            if (crash_snd_1_a[i])
                v_sound_sector[k]->DeleteSound(crash_snd_1_a[i]);
            if (crash_snd_2_a[i])
                v_sound_sector[k]->DeleteSound(crash_snd_2_a[i]);
        }
        if (door_open_snd_a)
            v_sound_sector[k]->DeleteSound(door_open_snd_a);
        if (door_close_snd_a)
            v_sound_sector[k]->DeleteSound(door_close_snd_a);
        if (puncture_snd_a)
            v_sound_sector[k]->DeleteSound(puncture_snd_a);
        for (i = 0; i < 2; i++)
        {
            if (engine_switch_snd_b[i])
                v_sound_sector[k]->DeleteSound(engine_switch_snd_b[i]);
        }
        if (engine_nfs_snd_b)
            v_sound_sector[k]->DeleteSound(engine_nfs_snd_b);
        if (engine_ai_snd_b)
            v_sound_sector[k]->DeleteSound(engine_ai_snd_b);
        for (i = 0; i < 5; i++)
        {
            if (engine_snd_1_b[i])
                v_sound_sector[k]->DeleteSound(engine_snd_1_b[i]);
        }
        for (i = 0; i < 5; i++)
        {
            if (engine_snd_2_b[i])
                v_sound_sector[k]->DeleteSound(engine_snd_2_b[i]);
        }
        for (i = 0; i < 5; i++)
        {
            if (engine_snd_reverse_b[i])
                v_sound_sector[k]->DeleteSound(engine_snd_reverse_b[i]);
        }
        if (idle_snd_b)
            v_sound_sector[k]->DeleteSound(idle_snd_b);
        if (environment_snd_b)
            v_sound_sector[k]->DeleteSound(environment_snd_b);
        if (horn_snd_b)
            v_sound_sector[k]->DeleteSound(horn_snd_b);
        if (siren_snd_b)
            v_sound_sector[k]->DeleteSound(siren_snd_b);
        if (handbrake_snd_b)
            v_sound_sector[k]->DeleteSound(handbrake_snd_b);
        for (i = 0; i < 2; i++)
        {
            if (gear_snd_b[i])
                v_sound_sector[k]->DeleteSound(gear_snd_b[i]);
        }
        if (skid_snd_b)
            v_sound_sector[k]->DeleteSound(skid_snd_b);
        if (unknown_998)
            v_sound_sector[k]->DeleteSound(unknown_998);
        if (wheel_snd_b)
            v_sound_sector[k]->DeleteSound(wheel_snd_b);
        if (tyre_break_snd_b)
            v_sound_sector[k]->DeleteSound(tyre_break_snd_b);
        i = 4;
        while (i--)
        {
            if (crash_snd_1_b[i])
                v_sound_sector[k]->DeleteSound(crash_snd_1_b[i]);
            if (crash_snd_2_b[i])
                v_sound_sector[k]->DeleteSound(crash_snd_2_b[i]);
        }
        if (door_open_snd_b)
            v_sound_sector[k]->DeleteSound(door_open_snd_b);
        if (door_close_snd_b)
            v_sound_sector[k]->DeleteSound(door_close_snd_b);
        if (puncture_snd_b)
            v_sound_sector[k]->DeleteSound(puncture_snd_b);
    }
}

// FUNCTION: GAME 0x4ebab0
void C_Vehicle::EngineSnd(bool on)
{
    bool idle = true;
    if (sounds_enabled) {
        if (engine_switch_snd_a[0] && engine_switch_snd_a[0]->IsPlaying(false))
            idle = false;
        if (engine_switch_snd_a[1] && engine_switch_snd_a[1]->IsPlaying(false))
            idle = false;
        if (engine_switch_snd_b[0] && engine_switch_snd_b[0]->IsPlaying(false))
            idle = false;
        if (engine_switch_snd_b[1] && engine_switch_snd_b[1]->IsPlaying(false))
            idle = false;
    }
    if (on) {
        if (!engine_starting && !engine_on && idle) {
            if (inside_view) {
                if (engine_switch_snd_a[0] && sounds_enabled) {
                    engine_switch_snd_a[0]->SetCurrTime(0);
                    engine_switch_snd_a[0]->SetOn(true);
                    engine_switch_snd_a[0]->SetVolume(sound_volume);
                }
            } else {
                if (engine_switch_snd_b[0] && sounds_enabled) {
                    engine_switch_snd_b[0]->SetCurrTime(0);
                    engine_switch_snd_b[0]->SetOn(true);
                    engine_switch_snd_b[0]->SetVolume(sound_volume);
                }
            }
            engine_starting = true;
        }
        if (engine_starting) {
            idle = true;
            if (sounds_enabled) {
                if (engine_switch_snd_a[0] && engine_switch_snd_a[0]->IsPlaying(false)) {
                    uint length = engine_switch_snd_a[0]->GetPlayTime();
                    if (length > 300 && length - engine_switch_snd_a[0]->GetCurrTime() > 300) {
                        start_timer = 0.0f;
                        idle = false;
                    }
                }
                if (engine_switch_snd_a[1] && engine_switch_snd_a[1]->IsPlaying(false)) {
                    uint length = engine_switch_snd_a[1]->GetPlayTime();
                    if (length > 300 && length - engine_switch_snd_a[1]->GetCurrTime() > 300) {
                        start_timer = 0.0f;
                        idle = false;
                    }
                }
                if (engine_switch_snd_b[0] && engine_switch_snd_b[0]->IsPlaying(false)) {
                    uint length = engine_switch_snd_b[0]->GetPlayTime();
                    if (length > 300 && length - engine_switch_snd_b[0]->GetCurrTime() > 300) {
                        start_timer = 0.0f;
                        idle = false;
                    }
                }
                if (engine_switch_snd_b[1] && engine_switch_snd_b[1]->IsPlaying(false)) {
                    uint length = engine_switch_snd_b[1]->GetPlayTime();
                    if (length > 300 && length - engine_switch_snd_b[1]->GetCurrTime() > 300) {
                        start_timer = 0.0f;
                        idle = false;
                    }
                }
            }
            if (idle) {
                engine_on = true;
                inside_sounds = inside_view;
            }
        }
    } else if (engine_starting) {
        SoundOff();
        if (inside_view) {
            if (engine_switch_snd_a[1] && sounds_enabled) {
                engine_switch_snd_a[1]->SetOn(true);
                engine_switch_snd_a[1]->SetVolume(sound_volume);
            }
        } else {
            if (engine_switch_snd_b[1] && sounds_enabled) {
                engine_switch_snd_b[1]->SetOn(true);
                engine_switch_snd_b[1]->SetVolume(sound_volume);
            }
        }
        if (engine_switch_snd_a[0])
            engine_switch_snd_a[0]->SetCurrTime(0);
        if (engine_switch_snd_a[1])
            engine_switch_snd_a[1]->SetCurrTime(0);
        if (engine_switch_snd_b[0])
            engine_switch_snd_b[0]->SetCurrTime(0);
        if (engine_switch_snd_b[1])
            engine_switch_snd_b[1]->SetCurrTime(0);
        engine_on = false;
        engine_starting = false;
        engine_stalled = false;
    }
}

// FUNCTION: GAME 0x4ebe40
void C_Vehicle::EngineFreq(float time)
{
    if (engine_on) {
        float saved_volume = sound_volume;
        start_timer += time;
        if (start_timer > 0.3f)
            start_timer = 0.3f;
        sound_volume = sound_volume * start_timer / 0.3f;
        float rot = rotations;
        if (rot < min_rotations)
            rot = min_rotations;
        else if (rot > max_rotations - 0.001f)
            rot = max_rotations - 0.001f;
        float freq;
        float vol;
        int i;
        if (inside_sounds != inside_view) {
            i = 5;
            while (i--) {
                if (inside_sounds) {
                    if (engine_snd_1_a[i])
                        engine_snd_1_a[i]->SetOn(false);
                } else {
                    if (engine_snd_1_b[i])
                        engine_snd_1_b[i]->SetOn(false);
                }
            }
            i = 5;
            while (i--) {
                if (inside_sounds) {
                    if (engine_snd_2_a[i])
                        engine_snd_2_a[i]->SetOn(false);
                } else {
                    if (engine_snd_2_b[i])
                        engine_snd_2_b[i]->SetOn(false);
                }
            }
            i = 5;
            while (i--) {
                if (inside_sounds) {
                    if (engine_snd_reverse_a[i])
                        engine_snd_reverse_a[i]->SetOn(false);
                } else {
                    if (engine_snd_reverse_b[i])
                        engine_snd_reverse_b[i]->SetOn(false);
                }
            }
            if (inside_sounds) {
                if (idle_snd_a)
                    idle_snd_a->SetOn(false);
                if (environment_snd_a)
                    environment_snd_a->SetOn(false);
            } else {
                if (idle_snd_b)
                    idle_snd_b->SetOn(false);
                if (environment_snd_b)
                    environment_snd_b->SetOn(false);
                if (engine_ai_snd_b)
                    engine_ai_snd_b->SetOn(false);
            }
            inside_sounds = inside_view;
        }
        if (!(detail_flags & VEHDETAIL_PLAYER) && !inside_sounds) {
            if (engine_ai_snd_b) {
                vol = engine_ai_volume_b;
                if (rot < engine_ai_rotations_full_b)
                    vol = (rot - min_rotations) / (engine_ai_rotations_full_b - min_rotations) * vol;
                freq = (rot - min_rotations) / ((max_rotations - min_rotations) / (engine_ai_pitch_max_b - engine_ai_pitch_min_b)) +
                        engine_ai_pitch_min_b;
                if (!engine_ai_snd_b->IsPlaying(false))
                    engine_ai_snd_b->SetOn(true);
                engine_ai_snd_b->SetFrequency(freq);
                engine_ai_snd_b->SetVolume(sound_volume * vol);
            }
        } else {
            if (gear >= 0) {
                i = 5;
                while (i--) {
                    if (inside_sounds) {
                        if (engine_snd_reverse_a[i])
                            engine_snd_reverse_a[i]->SetOn(false);
                    } else {
                        if (engine_snd_reverse_b[i])
                            engine_snd_reverse_b[i]->SetOn(false);
                    }
                }
            } else {
                i = 5;
                while (i--) {
                    if (inside_sounds) {
                        if (engine_snd_1_a[i])
                            engine_snd_1_a[i]->SetOn(false);
                    } else {
                        if (engine_snd_1_b[i])
                            engine_snd_1_b[i]->SetOn(false);
                    }
                }
                i = 5;
                while (i--) {
                    if (inside_sounds) {
                        if (engine_snd_2_a[i])
                            engine_snd_2_a[i]->SetOn(false);
                    } else {
                        if (engine_snd_2_b[i])
                            engine_snd_2_b[i]->SetOn(false);
                    }
                }
            }
            if (gear >= 0) {
                i = 5;
                while (i--) {
                    if (inside_sounds) {
                        if (engine_snd_1_a[i]) {
                            if (rot >= curves_a[0].rev_a_min[i] && rot <= curves_a[0].rev_a_max[i] &&
                                (!curves_a[0].flag[i] || gear)) {
                                vol = (curves_a[0].vol_min[i] - curves_a[0].vol_max[i]) * engine_load +
                                        curves_a[0].vol_max[i];
                                if (vol > 0.01f) {
                                    if (rot < curves_a[0].rev_b_min[i] &&
                                        curves_a[0].rev_a_min[i] != curves_a[0].rev_b_min[i])
                                        vol *= (rot - curves_a[0].rev_a_min[i]) / (curves_a[0].rev_b_min[i] -
                                                curves_a[0].rev_a_min[i]);
                                    else if (rot > curves_a[0].rev_b_max[i] &&
                                             curves_a[0].rev_a_max[i] != curves_a[0].rev_b_max[i])
                                        vol *= 1.0f - (rot - curves_a[0].rev_b_max[i]) / (curves_a[0].rev_a_max[i] -
                                                curves_a[0].rev_b_max[i]);
                                }
                                freq = (rot - curves_a[0].rev_a_min[i]) /
                                       ((curves_a[0].rev_a_max[i] - curves_a[0].rev_a_min[i]) /
                                        (curves_a[0].pitch_max[i] - curves_a[0].pitch_min[i])) +
                                       curves_a[0].pitch_min[i];
                                if (!engine_snd_1_a[i]->IsPlaying(false)) {
                                    if (vol > 0.01f) {
                                        engine_snd_1_a[i]->SetOn(true);
                                        engine_snd_1_a[i]->SetFrequency(freq);
                                        engine_snd_1_a[i]->SetVolume(sound_volume * vol);
                                    }
                                } else if (vol < 0.01f) {
                                    engine_snd_1_a[i]->SetOn(false);
                                } else {
                                    engine_snd_1_a[i]->SetFrequency(freq);
                                    engine_snd_1_a[i]->SetVolume(sound_volume * vol);
                                }
                            } else if (engine_snd_1_a[i]->IsPlaying(false)) {
                                engine_snd_1_a[i]->SetOn(false);
                            }
                        }
                    } else {
                        if (engine_snd_1_b[i]) {
                            if (rot >= curves_b[0].rev_a_min[i] && rot <= curves_b[0].rev_a_max[i] &&
                                (!curves_b[0].flag[i] || gear)) {
                                vol = (curves_b[0].vol_min[i] - curves_b[0].vol_max[i]) * engine_load +
                                        curves_b[0].vol_max[i];
                                if (vol > 0.01f) {
                                    if (rot < curves_b[0].rev_b_min[i] &&
                                        curves_b[0].rev_a_min[i] != curves_b[0].rev_b_min[i])
                                        vol *= (rot - curves_b[0].rev_a_min[i]) / (curves_b[0].rev_b_min[i] -
                                                curves_b[0].rev_a_min[i]);
                                    else if (rot > curves_b[0].rev_b_max[i] &&
                                             curves_b[0].rev_a_max[i] != curves_b[0].rev_b_max[i])
                                        vol *= 1.0f - (rot - curves_b[0].rev_b_max[i]) / (curves_b[0].rev_a_max[i] -
                                                curves_b[0].rev_b_max[i]);
                                }
                                freq = (rot - curves_b[0].rev_a_min[i]) /
                                       ((curves_b[0].rev_a_max[i] - curves_b[0].rev_a_min[i]) /
                                        (curves_b[0].pitch_max[i] - curves_b[0].pitch_min[i])) +
                                       curves_b[0].pitch_min[i];
                                if (!engine_snd_1_b[i]->IsPlaying(false)) {
                                    if (vol > 0.01f) {
                                        engine_snd_1_b[i]->SetOn(true);
                                        engine_snd_1_b[i]->SetFrequency(freq);
                                        engine_snd_1_b[i]->SetVolume(sound_volume * vol);
                                    }
                                } else if (vol < 0.01f) {
                                    engine_snd_1_b[i]->SetOn(false);
                                } else {
                                    engine_snd_1_b[i]->SetFrequency(freq);
                                    engine_snd_1_b[i]->SetVolume(sound_volume * vol);
                                }
                            } else if (engine_snd_1_b[i]->IsPlaying(false)) {
                                engine_snd_1_b[i]->SetOn(false);
                            }
                        }
                    }
                }
                i = 5;
                while (i--) {
                    if (inside_sounds) {
                        if (engine_snd_2_a[i]) {
                            if (rot >= curves_a[1].rev_a_min[i] && rot <= curves_a[1].rev_a_max[i] &&
                                (!curves_a[1].flag[i] || gear)) {
                                vol = (1.0f - engine_load) * (curves_a[1].vol_min[i] - curves_a[1].vol_max[i]) +
                                        curves_a[1].vol_max[i];
                                if (vol > 0.01f) {
                                    if (rot < curves_a[1].rev_b_min[i] &&
                                        curves_a[1].rev_a_min[i] != curves_a[1].rev_b_min[i])
                                        vol *= (rot - curves_a[1].rev_a_min[i]) / (curves_a[1].rev_b_min[i] -
                                                curves_a[1].rev_a_min[i]);
                                    else if (rot > curves_a[1].rev_b_max[i] &&
                                             curves_a[1].rev_a_max[i] != curves_a[1].rev_b_max[i])
                                        vol *= 1.0f - (rot - curves_a[1].rev_b_max[i]) / (curves_a[1].rev_a_max[i] -
                                                curves_a[1].rev_b_max[i]);
                                }
                                freq = (rot - curves_a[1].rev_a_min[i]) /
                                       ((curves_a[1].rev_a_max[i] - curves_a[1].rev_a_min[i]) /
                                        (curves_a[1].pitch_max[i] - curves_a[1].pitch_min[i])) +
                                       curves_a[1].pitch_min[i];
                                if (!engine_snd_2_a[i]->IsPlaying(false)) {
                                    if (vol > 0.01f) {
                                        engine_snd_2_a[i]->SetOn(true);
                                        engine_snd_2_a[i]->SetFrequency(freq);
                                        engine_snd_2_a[i]->SetVolume(sound_volume * vol);
                                    }
                                } else if (vol < 0.01f) {
                                    engine_snd_2_a[i]->SetOn(false);
                                } else {
                                    engine_snd_2_a[i]->SetFrequency(freq);
                                    engine_snd_2_a[i]->SetVolume(sound_volume * vol);
                                }
                            } else if (engine_snd_2_a[i]->IsPlaying(false)) {
                                engine_snd_2_a[i]->SetOn(false);
                            }
                        }
                    } else {
                        if (engine_snd_2_b[i]) {
                            if (rot >= curves_b[1].rev_a_min[i] && rot <= curves_b[1].rev_a_max[i] &&
                                (!curves_b[1].flag[i] || gear)) {
                                vol = (1.0f - engine_load) * (curves_b[1].vol_min[i] - curves_b[1].vol_max[i]) +
                                        curves_b[1].vol_max[i];
                                if (vol > 0.01f) {
                                    if (rot < curves_b[1].rev_b_min[i] &&
                                        curves_b[1].rev_a_min[i] != curves_b[1].rev_b_min[i])
                                        vol *= (rot - curves_b[1].rev_a_min[i]) / (curves_b[1].rev_b_min[i] -
                                                curves_b[1].rev_a_min[i]);
                                    else if (rot > curves_b[1].rev_b_max[i] &&
                                             curves_b[1].rev_a_max[i] != curves_b[1].rev_b_max[i])
                                        vol *= 1.0f - (rot - curves_b[1].rev_b_max[i]) / (curves_b[1].rev_a_max[i] -
                                                curves_b[1].rev_b_max[i]);
                                }
                                freq = (rot - curves_b[1].rev_a_min[i]) /
                                       ((curves_b[1].rev_a_max[i] - curves_b[1].rev_a_min[i]) /
                                        (curves_b[1].pitch_max[i] - curves_b[1].pitch_min[i])) +
                                       curves_b[1].pitch_min[i];
                                if (!engine_snd_2_b[i]->IsPlaying(false)) {
                                    if (vol > 0.01f) {
                                        engine_snd_2_b[i]->SetOn(true);
                                        engine_snd_2_b[i]->SetFrequency(freq);
                                        engine_snd_2_b[i]->SetVolume(sound_volume * vol);
                                    }
                                } else if (vol < 0.01f) {
                                    engine_snd_2_b[i]->SetOn(false);
                                } else {
                                    engine_snd_2_b[i]->SetFrequency(freq);
                                    engine_snd_2_b[i]->SetVolume(sound_volume * vol);
                                }
                            } else if (engine_snd_2_b[i]->IsPlaying(false)) {
                                engine_snd_2_b[i]->SetOn(false);
                            }
                        }
                    }
                }
            }
            if (gear < 0) {
                i = 5;
                while (i--) {
                    if (inside_sounds) {
                        if (engine_snd_reverse_a[i]) {
                            if (rot >= curves_a2.rev_a_min[i] && rot <= curves_a2.rev_a_max[i]) {
                                vol = (curves_a2.vol_min[i] - curves_a2.vol_max[i]) * engine_load +
                                        curves_a2.vol_max[i];
                                if (vol > 0.01f) {
                                    if (rot < curves_a2.rev_b_min[i] &&
                                        curves_a2.rev_a_min[i] != curves_a2.rev_b_min[i])
                                        vol *= (rot - curves_a2.rev_a_min[i]) / (curves_a2.rev_b_min[i] -
                                                curves_a2.rev_a_min[i]);
                                    else if (rot > curves_a2.rev_b_max[i] &&
                                             curves_a2.rev_a_max[i] != curves_a2.rev_b_max[i])
                                        vol *= 1.0f - (rot - curves_a2.rev_b_max[i]) / (curves_a2.rev_a_max[i] -
                                                curves_a2.rev_b_max[i]);
                                }
                                freq = (rot - curves_a2.rev_a_min[i]) /
                                       ((curves_a2.rev_a_max[i] - curves_a2.rev_a_min[i]) /
                                        (curves_a2.pitch_max[i] - curves_a2.pitch_min[i])) +
                                       curves_a2.pitch_min[i];
                                if (!engine_snd_reverse_a[i]->IsPlaying(false)) {
                                    if (vol > 0.01f) {
                                        engine_snd_reverse_a[i]->SetOn(true);
                                        engine_snd_reverse_a[i]->SetFrequency(freq);
                                        engine_snd_reverse_a[i]->SetVolume(sound_volume * vol);
                                    }
                                } else if (vol < 0.01f) {
                                    engine_snd_reverse_a[i]->SetOn(false);
                                } else {
                                    engine_snd_reverse_a[i]->SetFrequency(freq);
                                    engine_snd_reverse_a[i]->SetVolume(sound_volume * vol);
                                }
                            } else if (engine_snd_reverse_a[i]->IsPlaying(false)) {
                                engine_snd_reverse_a[i]->SetOn(false);
                            }
                        }
                    } else {
                        if (engine_snd_reverse_b[i]) {
                            if (rot >= curves_b2.rev_a_min[i] && rot <= curves_b2.rev_a_max[i]) {
                                vol = (curves_b2.vol_min[i] - curves_b2.vol_max[i]) * engine_load +
                                        curves_b2.vol_max[i];
                                if (vol > 0.01f) {
                                    if (rot < curves_b2.rev_b_min[i] &&
                                        curves_b2.rev_a_min[i] != curves_b2.rev_b_min[i])
                                        vol *= (rot - curves_b2.rev_a_min[i]) / (curves_b2.rev_b_min[i] -
                                                curves_b2.rev_a_min[i]);
                                    else if (rot > curves_b2.rev_b_max[i] &&
                                             curves_b2.rev_a_max[i] != curves_b2.rev_b_max[i])
                                        vol *= 1.0f - (rot - curves_b2.rev_b_max[i]) / (curves_b2.rev_a_max[i] -
                                                curves_b2.rev_b_max[i]);
                                }
                                freq = (rot - curves_b2.rev_a_min[i]) /
                                       ((curves_b2.rev_a_max[i] - curves_b2.rev_a_min[i]) /
                                        (curves_b2.pitch_max[i] - curves_b2.pitch_min[i])) +
                                       curves_b2.pitch_min[i];
                                if (!engine_snd_reverse_b[i]->IsPlaying(false)) {
                                    if (vol > 0.01f) {
                                        engine_snd_reverse_b[i]->SetOn(true);
                                        engine_snd_reverse_b[i]->SetFrequency(freq);
                                        engine_snd_reverse_b[i]->SetVolume(sound_volume * vol);
                                    }
                                } else if (vol < 0.01f) {
                                    engine_snd_reverse_b[i]->SetOn(false);
                                } else {
                                    engine_snd_reverse_b[i]->SetFrequency(freq);
                                    engine_snd_reverse_b[i]->SetVolume(sound_volume * vol);
                                }
                            } else if (engine_snd_reverse_b[i]->IsPlaying(false)) {
                                engine_snd_reverse_b[i]->SetOn(false);
                            }
                        }
                    }
                }
            }
        }
        if (inside_sounds) {
            if (idle_snd_a) {
                if (rot >= idle_rotations_min_a && rot <= idle_rotations_max_a) {
                    vol = (idle_rotations_max_a - rot) / (idle_rotations_max_a - idle_rotations_min_a) * idle_volume_a;
                    if (!idle_snd_a->IsPlaying(false)) {
                        if (vol > 0.01f) {
                            idle_snd_a->SetOn(true);
                            idle_snd_a->SetVolume(sound_volume * vol);
                        }
                    } else if (vol < 0.01f) {
                        idle_snd_a->SetOn(false);
                    } else {
                        idle_snd_a->SetVolume(sound_volume * vol);
                    }
                } else if (idle_snd_a->IsPlaying(false)) {
                    idle_snd_a->SetOn(false);
                }
            }
        } else {
            if (idle_snd_b) {
                if (rot >= idle_rotations_min_b && rot <= idle_rotations_max_b) {
                    vol = (idle_rotations_max_b - rot) / (idle_rotations_max_b - idle_rotations_min_b) * idle_volume_b;
                    if (!idle_snd_b->IsPlaying(false)) {
                        if (vol > 0.01f) {
                            idle_snd_b->SetOn(true);
                            idle_snd_b->SetVolume(sound_volume * vol);
                        }
                    } else if (vol < 0.01f) {
                        idle_snd_b->SetOn(false);
                    } else {
                        idle_snd_b->SetVolume(sound_volume * vol);
                    }
                } else if (idle_snd_b->IsPlaying(false)) {
                    idle_snd_b->SetOn(false);
                }
            }
        }
        sound_volume = saved_volume;
    }
}

// PS2 name
// FUNCTION: GAME 0x4ecde0
void C_Vehicle::EnvironmentalSnd()
{
    float volume = 1.0f;
    float speed = velocity.Magnitude();

    if (inside_sounds) {
        if (environment_snd_a) {
            if (speed > environment_speed_max_a)
                speed = environment_speed_max_a;
            if (speed >= environment_speed_min_a) {
                if (speed < environment_speed_full_a && environment_speed_full_a != environment_speed_min_a)
                    volume = (speed - environment_speed_min_a) / (environment_speed_full_a - environment_speed_min_a);
                float freq = (speed - environment_speed_min_a) / ((environment_speed_max_a - environment_speed_min_a) / (environment_pitch_max_a - environment_pitch_min_a)) +
                        environment_pitch_min_a;
                if (!environment_snd_a->IsPlaying(false)) {
                    if (volume > 0.01f) {
                        environment_snd_a->SetOn(true);
                        environment_snd_a->SetFrequency(freq);
                        environment_snd_a->SetVolume(sound_volume * volume);
                    }
                } else if (volume < 0.01f) {
                    environment_snd_a->SetOn(false);
                } else {
                    environment_snd_a->SetFrequency(freq);
                    environment_snd_a->SetVolume(sound_volume * volume);
                }
            } else if (environment_snd_a->IsPlaying(false)) {
                environment_snd_a->SetOn(false);
            }
        }
    } else if ((detail_flags & VEHDETAIL_PLAYER) && environment_snd_b) {
        if (speed > environment_speed_max_b)
            speed = environment_speed_max_b;
        if (speed >= environment_speed_min_b) {
            if (speed < environment_speed_full_b && environment_speed_full_b != environment_speed_min_b)
                volume = (speed - environment_speed_min_b) / (environment_speed_full_b - environment_speed_min_b);
            float freq = (speed - environment_speed_min_b) / ((environment_speed_max_b - environment_speed_min_b) / (environment_pitch_max_b - environment_pitch_min_b)) +
                    environment_pitch_min_b;
            if (!environment_snd_b->IsPlaying(false)) {
                if (volume > 0.01f) {
                    environment_snd_b->SetOn(true);
                    environment_snd_b->SetFrequency(freq);
                    environment_snd_b->SetVolume(sound_volume * volume);
                }
            } else if (volume < 0.01f) {
                environment_snd_b->SetOn(false);
            } else {
                environment_snd_b->SetFrequency(freq);
                environment_snd_b->SetVolume(sound_volume * volume);
            }
        } else if (environment_snd_b->IsPlaying(false)) {
            environment_snd_b->SetOn(false);
        }
    }
}

// PS2 name
// FUNCTION: GAME 0x4ed160
void C_Vehicle::CrashTyreSnd(bool on)
{
    if (on) {
        float volume = 1.0f;
        float d = velocity.Dot(model_dir);
        float speed = (float)fabs(d);

        if (inside_sounds) {
            if (puncture_snd_a) {
                if (speed > puncture_speed_max_a)
                    speed = puncture_speed_max_a;
                if (speed >= puncture_speed_min_a) {
                    if (speed < puncture_speed_full_a && puncture_speed_full_a != puncture_speed_min_a)
                        volume = (speed - puncture_speed_min_a) / (puncture_speed_full_a - puncture_speed_min_a);
                    float freq = (speed - puncture_speed_min_a) / ((puncture_speed_max_a - puncture_speed_min_a) / (puncture_pitch_max_a - puncture_pitch_min_a)) +
                            puncture_pitch_min_a;
                    if (!puncture_snd_a->IsPlaying(false)) {
                        if (volume > 0.01f) {
                            puncture_snd_a->SetOn(true);
                            puncture_snd_a->SetFrequency(freq);
                            puncture_snd_a->SetVolume(sound_volume * volume);
                        }
                    } else if (volume < 0.01f) {
                        puncture_snd_a->SetOn(false);
                    } else {
                        puncture_snd_a->SetFrequency(freq);
                        puncture_snd_a->SetVolume(sound_volume * volume);
                    }
                } else if (puncture_snd_a->IsPlaying(false)) {
                    puncture_snd_a->SetOn(false);
                }
            }
        } else if ((detail_flags & VEHDETAIL_PLAYER) && puncture_snd_b) {
            if (speed > puncture_speed_max_b)
                speed = puncture_speed_max_b;
            if (speed >= puncture_speed_min_b) {
                if (speed < puncture_speed_full_b && puncture_speed_full_b != puncture_speed_min_b)
                    volume = (speed - puncture_speed_min_b) / (puncture_speed_full_b - puncture_speed_min_b);
                float freq = (speed - puncture_speed_min_b) / ((puncture_speed_max_b - puncture_speed_min_b) / (puncture_pitch_max_b - puncture_pitch_min_b)) +
                        puncture_pitch_min_b;
                if (!puncture_snd_b->IsPlaying(false)) {
                    if (volume > 0.01f) {
                        puncture_snd_b->SetOn(true);
                        puncture_snd_b->SetFrequency(freq);
                        puncture_snd_b->SetVolume(sound_volume * volume);
                    }
                } else if (volume < 0.01f) {
                    puncture_snd_b->SetOn(false);
                } else {
                    puncture_snd_b->SetFrequency(freq);
                    puncture_snd_b->SetVolume(sound_volume * volume);
                }
            } else if (puncture_snd_b->IsPlaying(false)) {
                puncture_snd_b->SetOn(false);
            }
        }
    } else {
        if (puncture_snd_a)
            puncture_snd_a->SetOn(false);
        if (puncture_snd_b)
            puncture_snd_b->SetOn(false);
    }
}

// PS2 name
// FUNCTION: GAME 0x4ed4f0
void C_Vehicle::SkidSnd(float time)
{
    float max = 0.0f;

    for (int i = num_wheels; i--;) {
        S_wheel *w = wheels[i];
        if (!(w->flags & WHEELF_COLLISION))
            continue;
        if (!v_materials[s_material_conv_tbl[w->material]].has_skid_sound)
            continue;

        float skid = 0.0f;
        if (w->flags & WHEELF_LOCKED) {
            skid = 1.0f;
        } else if (w->slip_sin > w->skid_snd_angle_max) {
            skid = 1.0f;
        } else if (w->slip_sin > w->skid_snd_angle_min) {
            float t = (w->slip_sin - w->skid_snd_angle_min) / (w->skid_snd_angle_max - w->skid_snd_angle_min);
            if (t > skid)
                skid = t;
        }

        float sq = w->ground_velocity.Magnitude2();
        if (sq < 4.0f)
            skid = skid * sq * 0.25f;

        if (w->flags & WHEELF_SPINNING) {
            float a = rotations / gear_ratios[gear] * drive_wheel_circumference;
            float b = skid_spin_speed + speed;
            if (a > b) {
                float t;
                float &sp = speed;
                if (skid_spin_range + sp < a)
                    t = 1.0f;
                else
                    t = (a - b) / skid_spin_range;
                if (t > skid)
                    skid = t;
            }
        }

        if (skid > max)
            max = skid;
        if (max > 0.99999f) {
            max = 1.0f;
            break;
        }
    }

    float step = time * skid_volume_rate;
    if (step > max - skid_volume)
        skid_volume = max;
    else
        skid_volume += step;
    if (skid_volume >= 0.99999f)
        skid_volume = 1.0f;

    if (skid_volume < 0.01f) {
        if (skid_snd_a)
            skid_snd_a->SetOn(false);
        if (skid_snd_b)
            skid_snd_b->SetOn(false);
    } else if (inside_sounds) {
        if (skid_snd_a) {
            if (!skid_snd_a->IsPlaying(false))
                skid_snd_a->SetOn(true);
            skid_snd_a->SetVolume(sound_volume * skid_volume);
        }
        if (skid_snd_b)
            skid_snd_b->SetOn(false);
    } else {
        if (skid_snd_b) {
            if (!skid_snd_b->IsPlaying(false))
                skid_snd_b->SetOn(true);
            skid_snd_b->SetVolume(sound_volume * skid_volume);
        }
        if (skid_snd_a)
            skid_snd_a->SetOn(false);
    }
}

// PS2 name
// FUNCTION: GAME 0x4ed810
void C_Vehicle::GearSnd()
{
    if (detail_flags & VEHDETAIL_PLAYER) {
        bool idle = true;
        if (gear_snd_a[gear_snd_index] && gear_snd_a[gear_snd_index]->IsPlaying(false))
            idle = false;
        if (gear_snd_b[gear_snd_index] && gear_snd_b[gear_snd_index]->IsPlaying(false))
            return;
        if (idle) {
            gear_snd_index = rand() % 100;
            if (gear_snd_index > 79)
                gear_snd_index = 1;
            else
                gear_snd_index = 0;
            if (inside_sounds) {
                if (gear_snd_a[gear_snd_index]) {
                    gear_snd_a[gear_snd_index]->SetOn(true);
                    gear_snd_a[gear_snd_index]->SetVolume(sound_volume);
                }
            } else {
                if (gear_snd_b[gear_snd_index]) {
                    gear_snd_b[gear_snd_index]->SetOn(true);
                    gear_snd_b[gear_snd_index]->SetVolume(sound_volume);
                }
            }
        }
    }
}

// PS2 name
// FUNCTION: GAME 0x4ed910
void C_Vehicle::HandBrake()
{
    if (detail_flags & VEHDETAIL_PLAYER) {
        if (inside_sounds) {
            if (handbrake_snd_a && !handbrake_snd_a->IsPlaying(false) && !handbrake_snd_played) {
                handbrake_snd_a->SetOn(true);
                handbrake_snd_a->SetVolume(sound_volume);
            }
        } else {
            if (handbrake_snd_b && !handbrake_snd_b->IsPlaying(false) && !handbrake_snd_played) {
                handbrake_snd_b->SetOn(true);
                handbrake_snd_b->SetVolume(sound_volume);
            }
        }
        handbrake_snd_played = true;
    }
}

// FUNCTION: GAME 0x4ed9b0
void C_Vehicle::EngineSndNFS()
{
    bool idle = true;
    if (engine_nfs_snd_a && engine_nfs_snd_a->IsPlaying(false))
        idle = false;
    if (engine_nfs_snd_b && engine_nfs_snd_b->IsPlaying(false))
        return;
    if (idle) {
        if (inside_sounds) {
            if (engine_nfs_snd_a) {
                engine_nfs_snd_a->SetOn(true);
                engine_nfs_snd_a->SetVolume(sound_volume);
            }
        } else {
            if (engine_nfs_snd_b) {
                engine_nfs_snd_b->SetOn(true);
                engine_nfs_snd_b->SetVolume(sound_volume);
            }
        }
    }
}

// PS2 name
// FUNCTION: GAME 0x4eda40
void C_Vehicle::HornSnd(bool on)
{
    if (on) {
        if (inside_sounds) {
            if (horn_snd_a && !horn_snd_a->IsPlaying(false)) {
                horn_snd_a->SetOn(true);
                horn_snd_a->SetVolume(sound_volume);
            }
            if (horn_snd_b)
                horn_snd_b->SetOn(false);
        } else {
            if (horn_snd_b && !horn_snd_b->IsPlaying(false)) {
                horn_snd_b->SetOn(true);
                horn_snd_b->SetVolume(sound_volume);
            }
            if (horn_snd_a)
                horn_snd_a->SetOn(false);
        }
    } else {
        if (horn_snd_a)
            horn_snd_a->SetOn(false);
        if (horn_snd_b)
            horn_snd_b->SetOn(false);
    }
}

// PS2 name
// FUNCTION: GAME 0x4edb10
void C_Vehicle::SirenSnd(bool on)
{
    if (on) {
        if (inside_sounds) {
            if (siren_snd_a && !siren_snd_a->IsPlaying(false)) {
                siren_snd_a->SetOn(true);
                siren_snd_a->SetVolume(sound_volume);
            }
            if (siren_snd_b)
                siren_snd_b->SetOn(false);
        } else {
            if (siren_snd_b && !siren_snd_b->IsPlaying(false)) {
                siren_snd_b->SetOn(true);
                siren_snd_b->SetVolume(sound_volume);
            }
            if (siren_snd_a)
                siren_snd_a->SetOn(false);
        }
    } else {
        if (siren_snd_a)
            siren_snd_a->SetOn(false);
        if (siren_snd_b)
            siren_snd_b->SetOn(false);
    }
}

// FUNCTION: GAME 0x4edbe0
void C_Vehicle::TyreBreakSnd(int wheel)
{
    if (sounds_enabled) {
        if (inside_sounds) {
            if (tyre_break_snd_a) {
                tyre_break_snd_a->SetOn(true);
                tyre_break_snd_a->SetVolume(sound_volume);
            }
        } else {
            if (tyre_break_snd_b) {
                tyre_break_snd_b->SetOn(true);
                tyre_break_snd_b->SetVolume(sound_volume);
                tyre_break_snd_b->SetPos(wheels[wheel]->pos);
            }
        }
    }
}

// How long the other crash sound of a pair must have played before this one may start (ms; the name is a guess)
#define CRASHSND_REPLAY_TIME 800

// PS2 name (PS2's takes a float and a bool)
// FUNCTION: GAME 0x4edca0
void C_Vehicle::CrashSnd(float force, bool muted)
{
    if (inside_sounds) {
        if (force > crash_forces_a[0]) {
            if (force < crash_forces_a[1]) {
                if (crash_airborne_a[0] && muted)
                    return;
                if (crash_snd_1_a[0] && crash_snd_2_a[0]) {
                    if (rand() < RAND_MAX / 2) {
                        if (crash_snd_1_a[0]->IsPlaying(false))
                            return;
                        if (crash_snd_2_a[0]->IsPlaying(false) &&
                            crash_snd_2_a[0]->GetCurrTime() < CRASHSND_REPLAY_TIME)
                            return;
                        crash_snd_1_a[0]->SetOn(true);
                        crash_snd_1_a[0]->SetVolume(sound_volume);
                        return;
                    }
                    if (crash_snd_2_a[0]->IsPlaying(false))
                        return;
                    if (crash_snd_1_a[0]->IsPlaying(false) && crash_snd_1_a[0]->GetCurrTime() < CRASHSND_REPLAY_TIME)
                        return;
                    crash_snd_2_a[0]->SetOn(true);
                    crash_snd_2_a[0]->SetVolume(sound_volume);
                    return;
                } else if (crash_snd_1_a[0]) {
                    if (crash_snd_1_a[0]->IsPlaying(false))
                        return;
                    crash_snd_1_a[0]->SetOn(true);
                    crash_snd_1_a[0]->SetVolume(sound_volume);
                    return;
                } else if (crash_snd_2_a[0]) {
                    if (crash_snd_2_a[0]->IsPlaying(false))
                        return;
                    crash_snd_2_a[0]->SetOn(true);
                    crash_snd_2_a[0]->SetVolume(sound_volume);
                }
            } else if (force < crash_forces_a[2]) {
                if (crash_airborne_a[1] && muted)
                    return;
                if (crash_snd_1_a[1] && crash_snd_2_a[1]) {
                    if (rand() < RAND_MAX / 2) {
                        if (crash_snd_1_a[1]->IsPlaying(false))
                            return;
                        if (crash_snd_2_a[1]->IsPlaying(false) &&
                            crash_snd_2_a[1]->GetCurrTime() < CRASHSND_REPLAY_TIME)
                            return;
                        crash_snd_1_a[1]->SetOn(true);
                        crash_snd_1_a[1]->SetVolume(sound_volume);
                        return;
                    }
                    if (crash_snd_2_a[1]->IsPlaying(false))
                        return;
                    if (crash_snd_1_a[1]->IsPlaying(false) && crash_snd_1_a[1]->GetCurrTime() < CRASHSND_REPLAY_TIME)
                        return;
                    crash_snd_2_a[1]->SetOn(true);
                    crash_snd_2_a[1]->SetVolume(sound_volume);
                    return;
                } else if (crash_snd_1_a[1]) {
                    if (crash_snd_1_a[1]->IsPlaying(false))
                        return;
                    crash_snd_1_a[1]->SetOn(true);
                    crash_snd_1_a[1]->SetVolume(sound_volume);
                    return;
                } else if (crash_snd_2_a[1]) {
                    if (crash_snd_2_a[1]->IsPlaying(false))
                        return;
                    crash_snd_2_a[1]->SetOn(true);
                    crash_snd_2_a[1]->SetVolume(sound_volume);
                }
            } else if (force < crash_forces_a[3]) {
                if (crash_airborne_a[2] && muted)
                    return;
                if (crash_snd_1_a[2] && crash_snd_2_a[2]) {
                    if (rand() < RAND_MAX / 2) {
                        if (crash_snd_1_a[2]->IsPlaying(false))
                            return;
                        if (crash_snd_2_a[2]->IsPlaying(false) &&
                            crash_snd_2_a[2]->GetCurrTime() < CRASHSND_REPLAY_TIME)
                            return;
                        crash_snd_1_a[2]->SetOn(true);
                        crash_snd_1_a[2]->SetVolume(sound_volume);
                        return;
                    }
                    if (crash_snd_2_a[2]->IsPlaying(false))
                        return;
                    if (crash_snd_1_a[2]->IsPlaying(false) && crash_snd_1_a[2]->GetCurrTime() < CRASHSND_REPLAY_TIME)
                        return;
                    crash_snd_2_a[2]->SetOn(true);
                    crash_snd_2_a[2]->SetVolume(sound_volume);
                    return;
                } else if (crash_snd_1_a[2]) {
                    if (crash_snd_1_a[2]->IsPlaying(false))
                        return;
                    crash_snd_1_a[2]->SetOn(true);
                    crash_snd_1_a[2]->SetVolume(sound_volume);
                    return;
                } else if (crash_snd_2_a[2]) {
                    if (crash_snd_2_a[2]->IsPlaying(false))
                        return;
                    crash_snd_2_a[2]->SetOn(true);
                    crash_snd_2_a[2]->SetVolume(sound_volume);
                }
            } else {
                if (crash_airborne_a[3] && muted)
                    return;
                if (crash_snd_1_a[3] && crash_snd_2_a[3]) {
                    if (rand() < RAND_MAX / 2) {
                        if (crash_snd_1_a[3]->IsPlaying(false))
                            return;
                        if (crash_snd_2_a[3]->IsPlaying(false) &&
                            crash_snd_2_a[3]->GetCurrTime() < CRASHSND_REPLAY_TIME)
                            return;
                        crash_snd_1_a[3]->SetOn(true);
                        crash_snd_1_a[3]->SetVolume(sound_volume);
                        return;
                    }
                    if (crash_snd_2_a[3]->IsPlaying(false))
                        return;
                    if (crash_snd_1_a[3]->IsPlaying(false) && crash_snd_1_a[3]->GetCurrTime() < CRASHSND_REPLAY_TIME)
                        return;
                    crash_snd_2_a[3]->SetOn(true);
                    crash_snd_2_a[3]->SetVolume(sound_volume);
                    return;
                } else if (crash_snd_1_a[3]) {
                    if (crash_snd_1_a[3]->IsPlaying(false))
                        return;
                    crash_snd_1_a[3]->SetOn(true);
                    crash_snd_1_a[3]->SetVolume(sound_volume);
                    return;
                } else if (crash_snd_2_a[3]) {
                    if (crash_snd_2_a[3]->IsPlaying(false))
                        return;
                    crash_snd_2_a[3]->SetOn(true);
                    crash_snd_2_a[3]->SetVolume(sound_volume);
                }
            }
        }
    } else {
        if (force > crash_forces_b[0]) {
            if (force < crash_forces_b[1]) {
                if (crash_airborne_b[0] && muted)
                    return;
                if (crash_snd_1_b[0] && crash_snd_2_b[0]) {
                    if (rand() < RAND_MAX / 2) {
                        if (crash_snd_1_b[0]->IsPlaying(false))
                            return;
                        if (crash_snd_2_b[0]->IsPlaying(false) &&
                            crash_snd_2_b[0]->GetCurrTime() < CRASHSND_REPLAY_TIME)
                            return;
                        crash_snd_1_b[0]->SetOn(true);
                        crash_snd_1_b[0]->SetVolume(sound_volume);
                        return;
                    }
                    if (crash_snd_2_b[0]->IsPlaying(false))
                        return;
                    if (crash_snd_1_b[0]->IsPlaying(false) && crash_snd_1_b[0]->GetCurrTime() < CRASHSND_REPLAY_TIME)
                        return;
                    crash_snd_2_b[0]->SetOn(true);
                    crash_snd_2_b[0]->SetVolume(sound_volume);
                    return;
                } else if (crash_snd_1_b[0]) {
                    if (crash_snd_1_b[0]->IsPlaying(false))
                        return;
                    crash_snd_1_b[0]->SetOn(true);
                    crash_snd_1_b[0]->SetVolume(sound_volume);
                    return;
                } else if (crash_snd_2_b[0]) {
                    if (crash_snd_2_b[0]->IsPlaying(false))
                        return;
                    crash_snd_2_b[0]->SetOn(true);
                    crash_snd_2_b[0]->SetVolume(sound_volume);
                }
            } else if (force < crash_forces_b[2]) {
                if (crash_airborne_b[1] && muted)
                    return;
                if (crash_snd_1_b[1] && crash_snd_2_b[1]) {
                    if (rand() < RAND_MAX / 2) {
                        if (crash_snd_1_b[1]->IsPlaying(false))
                            return;
                        if (crash_snd_2_b[1]->IsPlaying(false) &&
                            crash_snd_2_b[1]->GetCurrTime() < CRASHSND_REPLAY_TIME)
                            return;
                        crash_snd_1_b[1]->SetOn(true);
                        crash_snd_1_b[1]->SetVolume(sound_volume);
                        return;
                    }
                    if (crash_snd_2_b[1]->IsPlaying(false))
                        return;
                    if (crash_snd_1_b[1]->IsPlaying(false) && crash_snd_1_b[1]->GetCurrTime() < CRASHSND_REPLAY_TIME)
                        return;
                    crash_snd_2_b[1]->SetOn(true);
                    crash_snd_2_b[1]->SetVolume(sound_volume);
                    return;
                } else if (crash_snd_1_b[1]) {
                    if (crash_snd_1_b[1]->IsPlaying(false))
                        return;
                    crash_snd_1_b[1]->SetOn(true);
                    crash_snd_1_b[1]->SetVolume(sound_volume);
                    return;
                } else if (crash_snd_2_b[1]) {
                    if (crash_snd_2_b[1]->IsPlaying(false))
                        return;
                    crash_snd_2_b[1]->SetOn(true);
                    crash_snd_2_b[1]->SetVolume(sound_volume);
                }
            } else if (force < crash_forces_b[3]) {
                if (crash_airborne_b[2] && muted)
                    return;
                if (crash_snd_1_b[2] && crash_snd_2_b[2]) {
                    if (rand() < RAND_MAX / 2) {
                        if (crash_snd_1_b[2]->IsPlaying(false))
                            return;
                        if (crash_snd_2_b[2]->IsPlaying(false) &&
                            crash_snd_2_b[2]->GetCurrTime() < CRASHSND_REPLAY_TIME)
                            return;
                        crash_snd_1_b[2]->SetOn(true);
                        crash_snd_1_b[2]->SetVolume(sound_volume);
                        return;
                    }
                    if (crash_snd_2_b[2]->IsPlaying(false))
                        return;
                    if (crash_snd_1_b[2]->IsPlaying(false) && crash_snd_1_b[2]->GetCurrTime() < CRASHSND_REPLAY_TIME)
                        return;
                    crash_snd_2_b[2]->SetOn(true);
                    crash_snd_2_b[2]->SetVolume(sound_volume);
                    return;
                } else if (crash_snd_1_b[2]) {
                    if (crash_snd_1_b[2]->IsPlaying(false))
                        return;
                    crash_snd_1_b[2]->SetOn(true);
                    crash_snd_1_b[2]->SetVolume(sound_volume);
                    return;
                } else if (crash_snd_2_b[2]) {
                    if (crash_snd_2_b[2]->IsPlaying(false))
                        return;
                    crash_snd_2_b[2]->SetOn(true);
                    crash_snd_2_b[2]->SetVolume(sound_volume);
                }
            } else {
                if (crash_airborne_b[3] && muted)
                    return;
                if (crash_snd_1_b[3] && crash_snd_2_b[3]) {
                    if (rand() < RAND_MAX / 2) {
                        if (crash_snd_1_b[3]->IsPlaying(false))
                            return;
                        if (crash_snd_2_b[3]->IsPlaying(false) &&
                            crash_snd_2_b[3]->GetCurrTime() < CRASHSND_REPLAY_TIME)
                            return;
                        crash_snd_1_b[3]->SetOn(true);
                        crash_snd_1_b[3]->SetVolume(sound_volume);
                        return;
                    }
                    if (crash_snd_2_b[3]->IsPlaying(false))
                        return;
                    if (crash_snd_1_b[3]->IsPlaying(false) && crash_snd_1_b[3]->GetCurrTime() < CRASHSND_REPLAY_TIME)
                        return;
                    crash_snd_2_b[3]->SetOn(true);
                    crash_snd_2_b[3]->SetVolume(sound_volume);
                    return;
                } else if (crash_snd_1_b[3]) {
                    if (crash_snd_1_b[3]->IsPlaying(false))
                        return;
                    crash_snd_1_b[3]->SetOn(true);
                    crash_snd_1_b[3]->SetVolume(sound_volume);
                    return;
                } else if (crash_snd_2_b[3]) {
                    if (crash_snd_2_b[3]->IsPlaying(false))
                        return;
                    crash_snd_2_b[3]->SetOn(true);
                    crash_snd_2_b[3]->SetVolume(sound_volume);
                }
            }
        }
    }
}

// PS2 name (PS2's takes a float)
// FUNCTION: GAME 0x4ee950
void C_Vehicle::WheelSnd()
{
    if (inside_sounds) {
        if (wheel_snd_a) {
            wheel_snd_a->SetOn(true);
            wheel_snd_a->SetVolume(sound_volume);
        }
    } else {
        if (wheel_snd_b) {
            wheel_snd_b->SetOn(true);
            wheel_snd_b->SetVolume(sound_volume);
        }
    }
}

// PS2 name
// FUNCTION: GAME 0x4ee9b0
void C_Vehicle::DoorSnd(int door, bool open)
{
    if (sounds_enabled) {
        if (open) {
            if (inside_sounds) {
                if (door_open_snd_a) {
                    door_open_snd_a->SetOn(true);
                    door_open_snd_a->SetVolume(sound_volume);
                    door_open_snd_a->SetPos(seats[door].door->pos);
                }
            } else {
                if (door_open_snd_b) {
                    door_open_snd_b->SetOn(true);
                    door_open_snd_b->SetVolume(sound_volume);
                    door_open_snd_b->SetPos(seats[door].door->pos);
                }
            }
        } else {
            if (inside_sounds) {
                if (door_close_snd_a) {
                    door_close_snd_a->SetOn(true);
                    door_close_snd_a->SetVolume(sound_volume);
                    door_close_snd_a->SetPos(seats[door].door->pos);
                }
            } else {
                if (door_close_snd_b) {
                    door_close_snd_b->SetOn(true);
                    door_close_snd_b->SetVolume(sound_volume);
                    door_close_snd_b->SetPos(seats[door].door->pos);
                }
            }
        }
    }
}

// PS2 name (PS2's takes a bool)
// FUNCTION: GAME 0x4eeb50
void C_Vehicle::MotorSoundOff()
{
    int i;
    for (i = 0; i < 5; i++) {
        if (engine_snd_1_a[i])
            engine_snd_1_a[i]->SetOn(false, true);
    }
    for (i = 0; i < 5; i++) {
        if (engine_snd_2_a[i])
            engine_snd_2_a[i]->SetOn(false, true);
    }
    for (i = 0; i < 5; i++) {
        if (engine_snd_reverse_a[i])
            engine_snd_reverse_a[i]->SetOn(false, true);
    }
    if (idle_snd_a)
        idle_snd_a->SetOn(false, true);
    if (engine_ai_snd_b)
        engine_ai_snd_b->SetOn(false, true);
    for (i = 0; i < 5; i++) {
        if (engine_snd_1_b[i])
            engine_snd_1_b[i]->SetOn(false, true);
    }
    for (i = 0; i < 5; i++) {
        if (engine_snd_2_b[i])
            engine_snd_2_b[i]->SetOn(false, true);
    }
    for (i = 0; i < 5; i++) {
        if (engine_snd_reverse_b[i])
            engine_snd_reverse_b[i]->SetOn(false, true);
    }
    if (idle_snd_b)
        idle_snd_b->SetOn(false, true);
}

// Switches all the vehicle's sounds off
// FUNCTION: GAME 0x4eec80
void C_Vehicle::SoundOff()
{
    int i;

    for (i = 0; i < 2; i++)
    {
        if (engine_switch_snd_a[i])
            engine_switch_snd_a[i]->SetOn(false, true);
    }
    if (engine_nfs_snd_a)
        engine_nfs_snd_a->SetOn(false, true);
    for (i = 0; i < 5; i++)
    {
        if (engine_snd_1_a[i])
            engine_snd_1_a[i]->SetOn(false, true);
    }
    for (i = 0; i < 5; i++)
    {
        if (engine_snd_2_a[i])
            engine_snd_2_a[i]->SetOn(false, true);
    }
    for (i = 0; i < 5; i++)
    {
        if (engine_snd_reverse_a[i])
            engine_snd_reverse_a[i]->SetOn(false, true);
    }
    if (idle_snd_a)
        idle_snd_a->SetOn(false, true);
    if (environment_snd_a)
        environment_snd_a->SetOn(false, true);
    if (horn_snd_a)
        horn_snd_a->SetOn(false, true);
    if (siren_snd_a)
        siren_snd_a->SetOn(false, true);
    if (handbrake_snd_a)
        handbrake_snd_a->SetOn(false, true);
    for (i = 0; i < 2; i++)
    {
        if (gear_snd_a[i])
            gear_snd_a[i]->SetOn(false, true);
    }
    if (skid_snd_a)
        skid_snd_a->SetOn(false, true);
    if (unknown_6b4)
        unknown_6b4->SetOn(false, true);
    if (wheel_snd_a)
        wheel_snd_a->SetOn(false, true);
    if (tyre_break_snd_a)
        tyre_break_snd_a->SetOn(false, true);
    i = 4;
    while (i--)
    {
        if (crash_snd_1_a[i])
            crash_snd_1_a[i]->SetOn(false, true);
        if (crash_snd_2_a[i])
            crash_snd_2_a[i]->SetOn(false, true);
    }
    if (door_open_snd_a)
        door_open_snd_a->SetOn(false, true);
    if (door_close_snd_a)
        door_close_snd_a->SetOn(false, true);
    if (puncture_snd_a)
        puncture_snd_a->SetOn(false, true);
    for (i = 0; i < 2; i++)
    {
        if (engine_switch_snd_b[i])
            engine_switch_snd_b[i]->SetOn(false, true);
    }
    if (engine_nfs_snd_b)
        engine_nfs_snd_b->SetOn(false, true);
    if (engine_ai_snd_b)
        engine_ai_snd_b->SetOn(false, true);
    for (i = 0; i < 5; i++)
    {
        if (engine_snd_1_b[i])
            engine_snd_1_b[i]->SetOn(false, true);
    }
    for (i = 0; i < 5; i++)
    {
        if (engine_snd_2_b[i])
            engine_snd_2_b[i]->SetOn(false, true);
    }
    for (i = 0; i < 5; i++)
    {
        if (engine_snd_reverse_b[i])
            engine_snd_reverse_b[i]->SetOn(false, true);
    }
    if (idle_snd_b)
        idle_snd_b->SetOn(false, true);
    if (environment_snd_b)
        environment_snd_b->SetOn(false, true);
    if (horn_snd_b)
        horn_snd_b->SetOn(false, true);
    if (siren_snd_b)
        siren_snd_b->SetOn(false, true);
    if (handbrake_snd_b)
        handbrake_snd_b->SetOn(false, true);
    for (i = 0; i < 2; i++)
    {
        if (gear_snd_b[i])
            gear_snd_b[i]->SetOn(false, true);
    }
    if (skid_snd_b)
        skid_snd_b->SetOn(false, true);
    if (unknown_998)
        unknown_998->SetOn(false, true);
    if (wheel_snd_b)
        wheel_snd_b->SetOn(false, true);
    if (tyre_break_snd_b)
        tyre_break_snd_b->SetOn(false, true);
    i = 4;
    while (i--)
    {
        if (crash_snd_1_b[i])
            crash_snd_1_b[i]->SetOn(false, true);
        if (crash_snd_2_b[i])
            crash_snd_2_b[i]->SetOn(false, true);
    }
    if (door_open_snd_b)
        door_open_snd_b->SetOn(false, true);
    if (door_close_snd_b)
        door_close_snd_b->SetOn(false, true);
    if (puncture_snd_b)
        puncture_snd_b->SetOn(false, true);
}

// After SoundOff (0x4eec80), before OpenSnd
// FUNCTION: GAME 0x4ef0d0
void C_Vehicle::SetSoundVolume(float volume)
{
    sound_volume = volume;
}

// The PC's only passes the call on to the sound cache (PS2's is 1156 bytes long)
// FUNCTION: GAME 0x4ef0e0
LS3D_RESULT C_Vehicle::OpenSnd(I3D_sound *snd, const char *name, uint flags)
{
    return sound_cache.Open(snd, name, flags, NULL, NULL, NULL);
}

// PS2 name and parameters. Creates the sound (or opens another file in the one there), as an ambient one at the scene's
// primary sector or as a point sound at the vehicle's model frame, with SetRange's four values; the PC's returns
// nothing
// FUNCTION: GAME 0x4ef110
void C_Vehicle::SoundInit(char *name, I3D_sound **snd, uint flags, float near_range, float far_range, float mid,
                          float mid_vol, bool loop, bool at_smoke)
{
    char old_name[0x80];

    if (strlen(name))
    {
        if (*snd)
        {
            ISND_source *src = (*snd)->GetSoundSource();
            strcpy(old_name, src ? src->GetFileName() : "");
            if (!strcmp(name, old_name))
                return;
            (*snd)->SetOn(false);
            if (OpenSnd(*snd, name, flags & I3DLOAD_SOUND_FREQUENCY))
            {
                (*snd)->Release();
                *snd = NULL;
                return;
            }
            (*snd)->SetOn(false);
            (*snd)->SetVolume(1.0f);
            (*snd)->SetOutVol(0.0f);
            if (loop)
                (*snd)->SetLoop(true);
            if (flags & VEHSND_AMBIENT)
            {
                (*snd)->SetSoundType(I3DSOUND_AMBIENT);
                (*snd)->SetCone(0.0f, 0.0f);
                (*snd)->LinkTo(scene->GetPrimarySector(), 0);
            }
            else
            {
                (*snd)->SetSoundType(I3DSOUND_POINT);
                (*snd)->SetCone(VEHSND_FULL_CONE, VEHSND_FULL_CONE);
                (*snd)->SetRange(near_range, far_range, mid, mid_vol);
                (*snd)->LinkTo(model_frame, 0);
            }
            if (at_smoke)
                (*snd)->SetPos(smoke_pos);
            (*snd)->Update();
        }
        else
        {
            *snd = (I3D_sound *)driver->CreateFrame(FRAME_SOUND);
            if (!*snd)
            {
                *snd = NULL; // the original stores it again
                return;
            }
            if (OpenSnd(*snd, name, flags & I3DLOAD_SOUND_FREQUENCY))
            {
                (*snd)->Release();
                *snd = NULL;
                return;
            }
            (*snd)->SetOn(false);
            (*snd)->SetVolume(1.0f);
            (*snd)->SetOutVol(0.0f);
            if (loop)
                (*snd)->SetLoop(true);
            if (flags & VEHSND_AMBIENT)
            {
                (*snd)->SetSoundType(I3DSOUND_AMBIENT);
                (*snd)->SetCone(0.0f, 0.0f);
                (*snd)->LinkTo(scene->GetPrimarySector(), 0);
            }
            else
            {
                (*snd)->SetSoundType(I3DSOUND_POINT);
                (*snd)->SetCone(VEHSND_FULL_CONE, VEHSND_FULL_CONE);
                (*snd)->SetRange(near_range, far_range, mid, mid_vol);
                (*snd)->LinkTo(model_frame, 0);
            }
            if (at_smoke)
                (*snd)->SetPos(smoke_pos);
            (*snd)->Update();
        }
    }
    else if (*snd)
    {
        (*snd)->LinkTo(NULL, 0);
        (*snd)->SetOn(false);
        (*snd)->Release();
        *snd = NULL;
    }
}

// Unlinks and releases all the vehicle's sounds (PS2 name)
// FUNCTION: GAME 0x4ef530
void C_Vehicle::ReleaseSounds()
{
    int i;

    for (i = 0; i < 2; i++)
    {
        if (engine_switch_snd_a[i])
        {
            engine_switch_snd_a[i]->LinkTo(NULL, 0);
            engine_switch_snd_a[i]->Release();
            engine_switch_snd_a[i] = NULL;
        }
    }
    if (engine_nfs_snd_a)
    {
        engine_nfs_snd_a->LinkTo(NULL, 0);
        engine_nfs_snd_a->Release();
        engine_nfs_snd_a = NULL;
    }
    for (i = 0; i < 5; i++)
    {
        if (engine_snd_1_a[i])
        {
            engine_snd_1_a[i]->LinkTo(NULL, 0);
            engine_snd_1_a[i]->Release();
            engine_snd_1_a[i] = NULL;
        }
    }
    for (i = 0; i < 5; i++)
    {
        if (engine_snd_2_a[i])
        {
            engine_snd_2_a[i]->LinkTo(NULL, 0);
            engine_snd_2_a[i]->Release();
            engine_snd_2_a[i] = NULL;
        }
    }
    for (i = 0; i < 5; i++)
    {
        if (engine_snd_reverse_a[i])
        {
            engine_snd_reverse_a[i]->LinkTo(NULL, 0);
            engine_snd_reverse_a[i]->Release();
            engine_snd_reverse_a[i] = NULL;
        }
    }
    if (idle_snd_a)
    {
        idle_snd_a->LinkTo(NULL, 0);
        idle_snd_a->Release();
        idle_snd_a = NULL;
    }
    if (environment_snd_a)
    {
        environment_snd_a->LinkTo(NULL, 0);
        environment_snd_a->Release();
        environment_snd_a = NULL;
    }
    if (horn_snd_a)
    {
        horn_snd_a->LinkTo(NULL, 0);
        horn_snd_a->Release();
        horn_snd_a = NULL;
    }
    if (siren_snd_a)
    {
        siren_snd_a->LinkTo(NULL, 0);
        siren_snd_a->Release();
        siren_snd_a = NULL;
    }
    if (handbrake_snd_a)
    {
        handbrake_snd_a->LinkTo(NULL, 0);
        handbrake_snd_a->Release();
        handbrake_snd_a = NULL;
    }
    for (i = 0; i < 2; i++)
    {
        if (gear_snd_a[i])
        {
            gear_snd_a[i]->LinkTo(NULL, 0);
            gear_snd_a[i]->Release();
            gear_snd_a[i] = NULL;
        }
    }
    if (skid_snd_a)
    {
        skid_snd_a->LinkTo(NULL, 0);
        skid_snd_a->Release();
        skid_snd_a = NULL;
    }
    if (unknown_6b4)
    {
        unknown_6b4->LinkTo(NULL, 0);
        unknown_6b4->Release();
        unknown_6b4 = NULL;
    }
    if (wheel_snd_a)
    {
        wheel_snd_a->LinkTo(NULL, 0);
        wheel_snd_a->Release();
        wheel_snd_a = NULL;
    }
    if (tyre_break_snd_a)
    {
        tyre_break_snd_a->LinkTo(NULL, 0);
        tyre_break_snd_a->Release();
        tyre_break_snd_a = NULL;
    }
    i = 4;
    while (i--)
    {
        if (crash_snd_1_a[i])
        {
            crash_snd_1_a[i]->LinkTo(NULL, 0);
            crash_snd_1_a[i]->Release();
            crash_snd_1_a[i] = NULL;
        }
        if (crash_snd_2_a[i])
        {
            crash_snd_2_a[i]->LinkTo(NULL, 0);
            crash_snd_2_a[i]->Release();
            crash_snd_2_a[i] = NULL;
        }
    }
    if (door_open_snd_a)
    {
        door_open_snd_a->LinkTo(NULL, 0);
        door_open_snd_a->Release();
        door_open_snd_a = NULL;
    }
    if (door_close_snd_a)
    {
        door_close_snd_a->LinkTo(NULL, 0);
        door_close_snd_a->Release();
        door_close_snd_a = NULL;
    }
    if (puncture_snd_a)
    {
        puncture_snd_a->LinkTo(NULL, 0);
        puncture_snd_a->Release();
        puncture_snd_a = NULL;
    }
    for (i = 0; i < 2; i++)
    {
        if (engine_switch_snd_b[i])
        {
            engine_switch_snd_b[i]->LinkTo(NULL, 0);
            engine_switch_snd_b[i]->Release();
            engine_switch_snd_b[i] = NULL;
        }
    }
    if (engine_nfs_snd_b)
    {
        engine_nfs_snd_b->LinkTo(NULL, 0);
        engine_nfs_snd_b->Release();
        engine_nfs_snd_b = NULL;
    }
    if (engine_ai_snd_b)
    {
        engine_ai_snd_b->LinkTo(NULL, 0);
        engine_ai_snd_b->Release();
        engine_ai_snd_b = NULL;
    }
    for (i = 0; i < 5; i++)
    {
        if (engine_snd_1_b[i])
        {
            engine_snd_1_b[i]->LinkTo(NULL, 0);
            engine_snd_1_b[i]->Release();
            engine_snd_1_b[i] = NULL;
        }
    }
    for (i = 0; i < 5; i++)
    {
        if (engine_snd_2_b[i])
        {
            engine_snd_2_b[i]->LinkTo(NULL, 0);
            engine_snd_2_b[i]->Release();
            engine_snd_2_b[i] = NULL;
        }
    }
    for (i = 0; i < 5; i++)
    {
        if (engine_snd_reverse_b[i])
        {
            engine_snd_reverse_b[i]->LinkTo(NULL, 0);
            engine_snd_reverse_b[i]->Release();
            engine_snd_reverse_b[i] = NULL;
        }
    }
    if (idle_snd_b)
    {
        idle_snd_b->LinkTo(NULL, 0);
        idle_snd_b->Release();
        idle_snd_b = NULL;
    }
    if (environment_snd_b)
    {
        environment_snd_b->LinkTo(NULL, 0);
        environment_snd_b->Release();
        environment_snd_b = NULL;
    }
    if (horn_snd_b)
    {
        horn_snd_b->LinkTo(NULL, 0);
        horn_snd_b->Release();
        horn_snd_b = NULL;
    }
    if (siren_snd_b)
    {
        siren_snd_b->LinkTo(NULL, 0);
        siren_snd_b->Release();
        siren_snd_b = NULL;
    }
    if (handbrake_snd_b)
    {
        handbrake_snd_b->LinkTo(NULL, 0);
        handbrake_snd_b->Release();
        handbrake_snd_b = NULL;
    }
    for (i = 0; i < 2; i++)
    {
        if (gear_snd_b[i])
        {
            gear_snd_b[i]->LinkTo(NULL, 0);
            gear_snd_b[i]->Release();
            gear_snd_b[i] = NULL;
        }
    }
    if (skid_snd_b)
    {
        skid_snd_b->LinkTo(NULL, 0);
        skid_snd_b->Release();
        skid_snd_b = NULL;
    }
    if (unknown_998)
    {
        unknown_998->LinkTo(NULL, 0);
        unknown_998->Release();
        unknown_998 = NULL;
    }
    if (wheel_snd_b)
    {
        wheel_snd_b->LinkTo(NULL, 0);
        wheel_snd_b->Release();
        wheel_snd_b = NULL;
    }
    if (tyre_break_snd_b)
    {
        tyre_break_snd_b->LinkTo(NULL, 0);
        tyre_break_snd_b->Release();
        tyre_break_snd_b = NULL;
    }
    i = 4;
    while (i--)
    {
        if (crash_snd_1_b[i])
        {
            crash_snd_1_b[i]->LinkTo(NULL, 0);
            crash_snd_1_b[i]->Release();
            crash_snd_1_b[i] = NULL;
        }
        if (crash_snd_2_b[i])
        {
            crash_snd_2_b[i]->LinkTo(NULL, 0);
            crash_snd_2_b[i]->Release();
            crash_snd_2_b[i] = NULL;
        }
    }
    if (door_open_snd_b)
    {
        door_open_snd_b->LinkTo(NULL, 0);
        door_open_snd_b->Release();
        door_open_snd_b = NULL;
    }
    if (door_close_snd_b)
    {
        door_close_snd_b->LinkTo(NULL, 0);
        door_close_snd_b->Release();
        door_close_snd_b = NULL;
    }
    if (puncture_snd_b)
    {
        puncture_snd_b->LinkTo(NULL, 0);
        puncture_snd_b->Release();
        puncture_snd_b = NULL;
    }
}

// The file's initializers by their compiler names, which reccmp pairs only by name: the original's
// .CRT$XCU entries and what they call, in the table's order (tools/enames.py keeps the names current)
// SYNTHETIC: GAME 0x4efb10
// $E29

// SYNTHETIC: GAME 0x4efb30
// $E28
