// The vehicles' effects (PS2 C_Vehicle_effects.cpp; the PC's file is most likely the one at 0x4d34b0-0x4df99c,
// docs/game-files.md, whose functions are at PS2's places from Slaif to UpdateBodyParticles): the skid marks, the
// deformation and the damage, the axles, the doors, the windows, the lights, the strips, the wheels' turning and the
// particles.

#define GAME_S_VECTOR_MAGNITUDE_STEPWISE
#define GAME_S_VECTOR_NORMALIZE_STRIP
#define GAME_S_VECTOR_NORMALIZE_YZX
#define GAME_I3D_FRAME_WORLD_DIR_YZX
#define GAME_S_VECTOR_NORMALIZE_SAVED_XYZ
#define GAME_S_VECTOR_NORMALIZE_CORNER
#include "vehicles/C_Vehicle.h"

#include <stdlib.h>
#include <string.h>

#include "IGraph/IGraph.h"
#include "vc6_inlining.h"

// A float's bits for the emitters' parameters, which take them in a dword (the name is ours). Not I3DFloatAsInt, whose
// address-taken local gets a slot for each call in these frames, where the original's calls share one
union FLOAT_BITS
{
    float f;
    uint u;
};

static inline uint FloatBits(float value)
{
    FLOAT_BITS bits;
    bits.f = value;
    return bits.u;
}

// At 0x4d3adc the join test sums the Z and X products before adding Y.
static __forceinline float SkidJoinDot(const S_vector &a, const S_vector &dir)
{
    return a.y * dir.y + (dir.z * a.z + dir.x * a.x);
}

// A wheel's skid marks (PS2 name): extends the mark being laid, and starts the next of the wheel's slaifs once it is
// 0.3 long. Each branch places the join piece itself, as PS2 has it (VC6 merges the two ends).
// In the start branch VC6 calls both constructors of slaif_pos out of line.
// FUNCTION: GAME 0x4d34b0
void C_Vehicle::Slaif(int wheel)
{
    VC6_LIMIT_INLINING(4);
    S_wheel *w = wheels[wheel];
    if (!(w->flags & WHEELF_COLLISION) || !v_materials[s_material_conv_tbl[w->material]].has_slaifs ||
        !w->ground_coll || (w->ground_coll->flags & COLLHF_MOVING))
    {
        SlaifEnd(wheel);
        return;
    }
    if (w->slaifs.size() <= w->next_slaif)
        return;
    uint cur = w->next_slaif;
    S_vector side;
    S_vector wv;
    int prev_i = cur - 1;
    // VC6 saves the current index after the bounds check and uses it when advancing the mark.
    const volatile uint saved_index = cur;
    if (prev_i < 0)
        prev_i = w->slaifs.size() - 1;
    if (!w->slaifs[cur].laying)
        w->slaifs[cur].model_1->SetOn(true);
    S_vector dir;
    if (w->slaifs[cur].laying)
    {
        S_vector prev = w->slaif_pos;
        dir = w->ground_normal * .05f + w->contact_pos - prev;
        float dist = dir.Magnitude();
        if (dist < .05f)
            return;
        if (dist > 5.0f)
        {
            SlaifEnd(wheel);
            return;
        }
        dir.NormalizeStepwiseZYX();
        S_vector heading = w->ground_velocity;
        if (heading.Dot(w->slaif_heading) < 0.0f)
        {
            SlaifEnd(wheel);
            Slaif(wheel);
            return;
        }
        if (!w->slaifs[cur].starting)
        {
            side = dir.Cross(w->ground_normal);
            S_vector a;
            a = w->slaif_corner_left - w->slaif_corner_right;
            float len = a.Magnitude();
            a.NormalizeCorner();
            float half;
            float h;
            if (SkidJoinDot(a, dir) < 0.0f)
            {
                prev = side * (w->width * .5f) + w->slaif_corner_right;
                a += side;
                wv = w->slaif_corner_left - (side * w->width + w->slaif_corner_right);
                half = wv.Magnitude() * .5f;
                h = (float)sqrt(len * len - half * half);
                if (!w->slaifs[prev_i].join_on)
                {
                    w->slaifs[prev_i].model_2->SetOn(true);
                    w->slaifs[prev_i].join_on = true;
                }
                w->slaifs[prev_i].model_2->SetPos(w->slaif_corner_right);
                w->slaifs[prev_i].model_2->SetDir1(a, w->ground_normal);
                w->slaifs[prev_i].visual_2->SetScale(S_vector(half * 2.0f, 1.0f, h));
                w->slaifs[prev_i].model_2->Update();
            }
            else
            {
                prev = w->slaif_corner_left - side * (w->width * .5f);
                a += side;
                a = -a;
                wv = w->slaif_corner_right - (w->slaif_corner_left - side * w->width);
                half = wv.Magnitude() * .5f;
                h = (float)sqrt(len * len - half * half);
                if (!w->slaifs[prev_i].join_on)
                {
                    w->slaifs[prev_i].model_2->SetOn(true);
                    w->slaifs[prev_i].join_on = true;
                }
                w->slaifs[prev_i].model_2->SetPos(w->slaif_corner_left);
                w->slaifs[prev_i].model_2->SetDir1(a, w->ground_normal);
                w->slaifs[prev_i].visual_2->SetScale(S_vector(half * 2.0f, 1.0f, h));
                w->slaifs[prev_i].model_2->Update();
            }
            dir = w->ground_normal * .05f + w->contact_pos - prev;
            dist = dir.Magnitude();
            dir.NormalizeStepwiseZYX();
        }
        if (dist <= .3f)
        {
            w->slaifs[cur].model_1->SetPos(prev);
            w->slaifs[cur].model_1->SetDir1(dir, w->ground_normal);
            w->slaifs[cur].visual_1->SetScale(S_vector(w->width, 1.0f, dist));
            w->slaifs[cur].model_1->Update();
            return;
        }
        w->slaif_corner_left = dir.Cross(w->ground_normal);
        w->slaif_corner_left.Normalize();
        w->slaif_corner_left *= w->width * .5f;
        w->slaif_corner_right = -w->slaif_corner_left;
        w->slaifs[cur].model_1->SetPos(prev);
        w->slaifs[cur].model_1->SetDir1(dir, w->ground_normal);
        w->slaifs[cur].visual_1->SetScale(S_vector(w->width, 1.0f, .3f));
        w->slaifs[cur].model_1->Update();
        w->slaifs[cur].laying = false;
        w->slaifs[cur].starting = false;
        uint next = saved_index + 1;
        if (next >= w->slaifs.size())
            next = 0;
        w->next_slaif = next;
        dir *= .3f;
        prev += dir;
        w->slaif_corner_left += prev;
        w->slaif_corner_right += prev;
        w->slaif_pos = prev;
        w->slaifs[next].model_1->SetPos(prev);
        w->slaifs[next].visual_1->SetScale(S_vector(w->width, 1.0f, .01f));
        w->slaifs[next].model_1->Update();
        if (!w->slaifs[next].laying)
            w->slaifs[next].model_1->SetOn(true);
        w->slaifs[next].laying = true;
        w->slaifs[next].starting = false;
        w->slaif_heading = w->ground_velocity;
        w->slaif_heading.NormalizeSavedXYZ();
        Slaif(wheel);
    }
    else
    {
        w->slaifs[cur].laying = true;
        w->slaif_pos = w->ground_normal * .05f + w->contact_pos;
        w->slaifs[cur].model_1->SetPos(w->slaif_pos);
        w->slaifs[cur].visual_1->SetScale(S_vector(w->width, 1.0f, .01f));
        w->slaifs[cur].model_1->Update();
        w->slaifs[cur].starting = true;
        w->slaif_heading = w->ground_velocity;
        w->slaif_heading.NormalizeSavedXYZ();
    }
}

// Ends a wheel's skid mark: the next pair of its marks is the next to be drawn (PS2 name)
// FUNCTION: GAME 0x4d4c90
void C_Vehicle::SlaifEnd(int wheel)
{
    S_wheel *w = wheels[wheel];
    if (w->slaifs.size() > w->next_slaif)
    {
        if (w->slaifs[w->next_slaif].laying)
        {
            w->slaifs[w->next_slaif].laying = false;
            w->next_slaif++;
            if (w->next_slaif >= w->slaifs.size())
                w->next_slaif = 0;
        }
    }
}

// The bumpers' zones moved to the end, and a copy of each zone's mesh (and the glass's material) kept as it is now
// (PS2 name)
// FUNCTION: GAME 0x4d4d30
bool C_Vehicle::PrepareDeformZone()
{
    int last = deform_zones.size() - 1;
    int i;
    for (i = deform_zones.size(); i--;)
    {
        if (deform_zones[i].type == DEFZONE_BUMPER)
        {
            if (i < last)
            {
                S_DEFORM_ZONE tmp = deform_zones[last];
                deform_zones[last] = deform_zones[i];
                deform_zones[i] = tmp;
                last--;
            }
            else
                last--;
        }
    }
    for (i = 0; i < deform_zones.size(); i++)
    {
        S_DEFORM_ZONE zone;
        memcpy(&zone, &deform_zones[i], sizeof(zone));
        zone.mesh = driver->CreateMesh();
        if (!zone.mesh)
            return false;
        if (zone.mesh->Duplicate(deform_zones[i].mesh))
            return false;
        for (int lod = zone.mesh->NumLODs() - 1; lod > 1; lod--)
            zone.mesh->SetLOD(NULL, lod);
        if (deform_zones[i].type == DEFZONE_GLASS)
        {
            I3D_face_group *fgroup = zone.mesh->GetLOD(0)->GetFGroup(0);
            zone.material = fgroup->GetMaterial();
            zone.material->AddRef();
            deform_zones[i].material = driver->CreateMaterial();
            deform_zones[i].material->Duplicate(fgroup->GetMaterial());
        }
        deform_zones_orig.push_back(zone);
    }
    return true;
}

// The windows' cracked texture (PS2 name)
// FUNCTION: GAME 0x4d5150
bool C_Vehicle::InitDeformGlassTexture(const char *glass_texture, const char *glass_alpha_texture)
{
    if (glass_texture && glass_alpha_texture)
    {
        for (uint i = 0; i < deform_zones.size(); i++)
        {
            if (deform_zones[i].type == DEFZONE_GLASS)
            {
                ITexture *texture;
                if (!igraph->CreateITexture("2ft19r.bmp", "2ft19r+.bmp", 4, &texture))
                {
                    deform_zones[i].material->SetTexture(texture);
                    texture->Release();
                }
            }
        }
    }
    return true;
}

// The deform zones put back as they were (not at Init, where they still are), the zones' state cleared; the vehicles'
// callback told (PS2 name)
// FUNCTION: GAME 0x4d51f0
void C_Vehicle::InitDeform(bool init)
{
    for (int i = deform_zones.size(); i--;)
    {
        if (deform_zones_orig.size() > i)
        {
            if (!init)
            {
                I3D_mesh_level *orig_level = deform_zones_orig[i].mesh->GetLOD(0);
                I3D_mesh_level *level = deform_zones[i].mesh->GetLOD(0);
                I3D_vertex *orig_verts = orig_level->LockVertices(0);
                I3D_vertex *verts = level->LockVertices(0);
                for (int v = level->num_vertices; v--;)
                    verts[v].pos = orig_verts[v].pos;
                orig_level->UnlockVertices();
                level->UnlockVertices();
                if (deform_zones_orig[i].mesh->NumLODs() > 1)
                {
                    orig_level = deform_zones_orig[i].mesh->GetLOD(1);
                    level = deform_zones[i].mesh->GetLOD(1);
                    if (orig_level && level)
                    {
                        orig_verts = orig_level->LockVertices(0);
                        verts = level->LockVertices(0);
                        for (int v = level->num_vertices; v--;)
                            verts[v].pos = orig_verts[v].pos;
                        orig_level->UnlockVertices();
                        level->UnlockVertices();
                    }
                }
                if (deform_zones[i].type == DEFZONE_GLASS)
                {
                    I3D_face_group *fgroup = deform_zones[i].mesh->GetLOD(0)->GetFGroup(0);
                    fgroup->SetMaterial(deform_zones_orig[i].material);
                    deform_zones[i].frame->SetOn(true);
                }
                deform_zones[i].mesh->GetLOD(0)->UpdateBBox();
                if (deform_zones_orig[i].mesh->NumLODs() > 1)
                    deform_zones[i].mesh->GetLOD(1)->UpdateBBox();
                deform_zones[i].mesh->UpdateBoundVolume();
                ((I3D_object *)deform_zones[i].frame)->UpdateVertices(0);
                if (deform_zones_orig[i].mesh->NumLODs() > 1)
                    ((I3D_object *)deform_zones[i].frame)->UpdateVertices(0);
                deform_zones[i].frame->SetOn(true);
                deform_zones[i].frame->Update();
                deform_zones[i].flags = 0;
            }
            deform_zones[i].energy = deform_zones[i].max_energy;
        }
    }
    if (callback_VR)
        callback_VR(callback_context);
}

// The vehicle repaired, in the state InitDeform leaves it (PS2 name)
// FUNCTION: GAME 0x4d54e0
void C_Vehicle::InitDamage()
{
    motor_energy = motor_max_energy;
    gearbox_energy = gearbox_max_energy;
    motor_power_factor = 1.0f;
    for (int i = 0; i < num_wheels; i++)
    {
        wheels[i]->bend_angle = 0.0f;
        wheels[i]->energy = wheels[i]->max_energy;
    }
    for (int j = lamps.size(); j--;)
    {
        lamps[j].energy = lamp_max_energy;
        lamps[j].flags = lamps[j].flags & ~LIGHTF_BROKEN;
    }
    for (int k = light_projectors.size(); k--;)
    {
        light_projectors[k].flags = LPROJF_TEXTURE_3 | LPROJF_TEXTURE_2;
        light_projectors[k].projector->SetTexture(light_projectors[k].texture_1);
        light_projectors[k].light->SetDiffusePower(2.0f);
    }
}

// A hit on the vehicle at pos, from dir: the lights, the deform zones and the wheels within radius of it take the
// the given force (PS2 name; the parameters' names are guesses)
// FUNCTION: GAME 0x4d5610
void C_Vehicle::Deform(const S_vector &pos, const S_vector &dir, float radius, float force, uint flags,
                       const S_vector *p)
{
    int i;
    uint j;
    S_vector lpos;
    uint no_damage = flags & DEFORMF_NO_DAMAGE;
    float amount;
    if (!no_damage)
    {
        if ((flags & DEFORMF_FORCE) || lamp_min_force < force)
        {
            // Scale the absorption percentage before applying the impact force (0x4d5656).
            float absorbed = lamp_absorb_pct;
            absorbed *= .01f;
            absorbed *= force;
            float light_damage = (force - absorbed) / lamp_full_force * lamp_max_energy;
            for (i = lamps.size(); i--;)
            {
                if (lamps[i].flags & LIGHTF_BROKEN)
                    continue;
                if (!(lamps[i].deform_zone & LIGHT_NO_DEFORM_ZONE) &&
                    deform_zones[lamps[i].deform_zone].type == DEFZONE_LIGHT)
                    continue;
                I3D_frame *frm = lamps[i].frame;
                const int &in_radius = (frm->GetWorldPos() - pos).Magnitude2() < radius * radius;
                if (in_radius)
                {
                    lamps[i].energy -= light_damage;
                    if (lamps[i].energy < lamp_break_energy)
                        lamps[i].flags |= LIGHTF_BROKEN;
                    if (lamps[i].energy < 0.0f)
                        lamps[i].energy = 0.0f;
                    if (lamps[i].flags & LIGHTF_SPECIAL_PROJECTOR)
                    {
                        if (lamps[i].frame->GetPos().x < 0.0f)
                            SwitchSpecialProjectorTexture(lamps[i].projector, LPROJF_TEXTURE_3);
                        else
                            SwitchSpecialProjectorTexture(lamps[i].projector, LPROJF_TEXTURE_2);
                    }
                }
            }
        }
    }
    float radius_2 = radius * radius;
    for (i = deform_zones.size(); i--;)
    {
        if (deform_zones[i].flags & DEFZONEF_HIDDEN)
            continue;
        if (!(flags & DEFORMF_FORCE) && !(deform_zones[i].min_force < force))
            continue;
        amount = force - (deform_zones[i].absorb_pct * .01f) * force;
        // The original rounds amount to float before dividing at 0x4d5881.
        const float full_force = deform_zones[i].full_force;
        float ratio = amount / full_force;
        if (ratio > 1.0f)
            ratio = 1.0f;
        I3D_mesh_level *orig_level = deform_zones_orig[i].mesh->GetLOD(0);
        I3D_mesh_level *level = deform_zones[i].mesh->GetLOD(0);
        I3D_vertex *orig_verts = orig_level->LockVertices(0);
        I3D_vertex *verts = level->LockVertices(0);
        S_matrix mat = deform_zones[i].frame->GetMatrix();
        mat.Invert();
        lpos = pos * mat;
        mat._41 = mat._42 = mat._43 = 0.0f;
        S_vector ldir = dir * mat;
        if (fabs(ldir.x) > deform_zones[i].max_deform_x)
        {
            if (ldir.x > 0.0f)
                ldir.x = deform_zones[i].max_deform_x;
            else
                ldir.x = -deform_zones[i].max_deform_x;
        }
        if (fabs(ldir.y) > deform_zones[i].max_deform_y)
        {
            if (ldir.y > 0.0f)
                ldir.y = deform_zones[i].max_deform_y;
            else
                ldir.y = -deform_zones[i].max_deform_y;
        }
        if (fabs(ldir.z) > deform_zones[i].max_deform_z)
        {
            if (ldir.z > 0.0f)
                ldir.z = deform_zones[i].max_deform_z;
            else
                ldir.z = -deform_zones[i].max_deform_z;
        }
        bool deformed0 = false;
        for (j = level->num_vertices; j--;)
        {
            if ((verts[j].pos - lpos).Magnitude2() < radius_2)
            {
                deformed0 = true;
                verts[j].pos += (ldir * (((rand() % 10) * .1f) * .3f + .7f)) * ratio;
                S_vector delta = verts[j].pos - orig_verts[j].pos;
                if (fabs(delta.x) > deform_zones[i].max_deform_x)
                {
                    if (delta.x > 0.0f)
                        delta.x = deform_zones[i].max_deform_x;
                    else
                        delta.x = -deform_zones[i].max_deform_x;
                }
                if (fabs(delta.y) > deform_zones[i].max_deform_y)
                {
                    if (delta.y > 0.0f)
                        delta.y = deform_zones[i].max_deform_y;
                    else
                        delta.y = -deform_zones[i].max_deform_y;
                }
                if (fabs(delta.z) > deform_zones[i].max_deform_z)
                {
                    if (delta.z > 0.0f)
                        delta.z = deform_zones[i].max_deform_z;
                    else
                        delta.z = -deform_zones[i].max_deform_z;
                }
                verts[j].pos = orig_verts[j].pos + delta;
            }
        }
        orig_level->UnlockVertices();
        level->UnlockVertices();
        bool deformed1 = false;
        if (deform_zones_orig[i].mesh->NumLODs() > 1)
        {
            orig_level = deform_zones_orig[i].mesh->GetLOD(1);
            level = deform_zones[i].mesh->GetLOD(1);
            if (orig_level && level)
            {
                orig_verts = orig_level->LockVertices(0);
                verts = level->LockVertices(0);
                for (j = level->num_vertices; j--;)
                {
                    if ((verts[j].pos - lpos).Magnitude2() < radius_2)
                    {
                        deformed1 = true;
                        verts[j].pos += (ldir * (((rand() % 10) * .1f) * .3f + .7f)) * ratio;
                        S_vector delta = verts[j].pos - orig_verts[j].pos;
                        if (fabs(delta.x) > deform_zones[i].max_deform_x)
                        {
                            if (delta.x > 0.0f)
                                delta.x = deform_zones[i].max_deform_x;
                            else
                                delta.x = -deform_zones[i].max_deform_x;
                        }
                        if (fabs(delta.y) > deform_zones[i].max_deform_y)
                        {
                            if (delta.y > 0.0f)
                                delta.y = deform_zones[i].max_deform_y;
                            else
                                delta.y = -deform_zones[i].max_deform_y;
                        }
                        if (fabs(delta.z) > deform_zones[i].max_deform_z)
                        {
                            if (delta.z > 0.0f)
                                delta.z = deform_zones[i].max_deform_z;
                            else
                                delta.z = -deform_zones[i].max_deform_z;
                        }
                        verts[j].pos = orig_verts[j].pos + delta;
                    }
                }
                orig_level->UnlockVertices();
                level->UnlockVertices();
            }
        }
        if (callback_DVP)
        {
            if (!deformed0 && !deformed1)
            {
                callback_DVP(callback_context, deform_zones[i].frame, deform_zones[i].type, pos, dir * force, false);
                continue;
            }
        }
        else if (!deformed0 && !deformed1)
            continue;
        if (callback_DVP)
            callback_DVP(callback_context, deform_zones[i].frame, deform_zones[i].type, pos, dir * force, true);
        if (deform_zones[i].type == DEFZONE_BUMPER)
            force = amount;
        damage_flags |= VEHDAMAGEF_DEFORMED;
        if (deformed0)
            deform_zones[i].mesh->GetLOD(0)->UpdateBBox();
        if (deformed1)
            deform_zones[i].mesh->GetLOD(1)->UpdateBBox();
        deform_zones[i].mesh->UpdateBoundVolume();
        ((I3D_object *)deform_zones[i].frame)->UpdateVertices(0);
        deform_zones[i].frame->Update();
        if (no_damage)
            continue;
        if (!(deform_zones[i].flags & DEFZONEF_DAMAGED))
        {
            deform_zones[i].energy -= (amount / deform_zones[i].full_force) * deform_zones[i].max_energy;
            if (deform_zones[i].energy < 0.0f)
                deform_zones[i].energy = 0.0f;
        }
        deform_zones[i].flags |= DEFZONEF_DAMAGED;
        damage_flags |= VEHDAMAGEF_PARTS;
        if (deform_zones[i].type == DEFZONE_GLASS)
            DeformGlass(i, dir);
        if (deform_zones[i].energy <= 0.0f)
        {
            I3D_frame *frm = deform_zones[i].frame;
            S_vector rel = frm->GetWorldPos() - world_pos;
            S_vector vel = velocity - angular_velocity.Cross(rel);
            callback_PD(callback_context, i, vel, p);
            for (j = lamps.size(); j--;)
            {
                if (lamps[j].frame == deform_zones[i].frame)
                {
                    lamps[j].energy = 0.0f;
                    lamps[j].flags |= LIGHTF_BROKEN;
                    if (lamps[j].flags & LIGHTF_SPECIAL_PROJECTOR)
                    {
                        if (lamps[j].frame->GetPos().x < 0.0f)
                            SwitchSpecialProjectorTexture(lamps[j].projector, LPROJF_TEXTURE_3);
                        else
                            SwitchSpecialProjectorTexture(lamps[j].projector, LPROJF_TEXTURE_2);
                    }
                }
            }
        }
        else if (deform_zones[i].type == DEFZONE_LIGHT)
        {
            for (j = lamps.size(); j--;)
            {
                if (lamps[j].deform_zone == i)
                {
                    lamps[j].energy = deform_zones[i].energy;
                    if (lamps[j].energy < lamp_break_energy)
                    {
                        lamps[j].flags |= LIGHTF_BROKEN;
                        if (lamps[j].flags & LIGHTF_SPECIAL_PROJECTOR)
                        {
                            if (lamps[j].frame->GetPos().x < 0.0f)
                                SwitchSpecialProjectorTexture(lamps[j].projector, LPROJF_TEXTURE_3);
                            else
                                SwitchSpecialProjectorTexture(lamps[j].projector, LPROJF_TEXTURE_2);
                        }
                    }
                }
            }
        }
    }
    if (!no_damage && (detail_flags & VEHDETAIL_DAMAGE))
    {
        lpos = pos * inv_model_matrix;
        for (i = num_wheels; i--;)
        {
            S_wheel *wheel = wheels[i];
            if (wheel->flags & WHEELF_DROPPED_OUT)
                continue;
            if (!(force > wheel->min_force))
                continue;
            if ((wheel->pos - lpos).Magnitude() < 1.0f)
            {
                damage_flags |= VEHDAMAGEF_PARTS;
                if (!(wheel->flags & WHEELF_DAMAGED))
                {
                    wheel->flags |= WHEELF_DAMAGED;
                    wheel->energy -= (force - (wheel->absorb_pct * .01f) * force) / wheel->full_force *
                        wheel->max_energy;
                    if (wheel->energy < 0.0f)
                    {
                        wheel->energy = 0.0f;
                        S_vector rel = wheel->world_pos - world_pos;
                        S_vector vel = velocity - angular_velocity.Cross(rel);
                        callback_PDW(callback_context, i, vel, NULL);
                    }
                }
            }
        }
    }
}

// A special projector's texture switched by the bits of texture (PS2 name)
// FUNCTION: GAME 0x4d6580
bool C_Vehicle::SwitchSpecialProjectorTexture(I3D_frame *frm, ushort texture)
{
    int i;
    for (i = light_projectors.size(); i--;)
    {
        if (light_projectors[i].projector == frm)
            break;
    }
    if (i >= 0)
    {
        light_projectors[i].flags &= texture;
        if (light_projectors[i].flags & LPROJF_TEXTURE_3)
            light_projectors[i].projector->SetTexture(light_projectors[i].texture_3);
        else if (light_projectors[i].flags & LPROJF_TEXTURE_2)
            light_projectors[i].projector->SetTexture(light_projectors[i].texture_2);
        light_projectors[i].projector->Update();
        light_projectors[i].light->SetDiffusePower(1.0f);
        light_projectors[i].light->Update();
    }
    return false;
}

// A glass deform zone broken by a hit from dir (PS2 name)
// FUNCTION: GAME 0x4d6670
void C_Vehicle::DeformGlass(int zone, const S_vector &dir)
{
    if (deform_zones[zone].energy < deform_zones[zone].break_energy)
    {
        I3D_face_group *fgroup = deform_zones[zone].mesh->GetLOD(0)->GetFGroup(0);
        fgroup->SetMaterial(deform_zones[zone].material);
    }
    if (deform_zones[zone].energy <= 0.0f)
    {
        deform_zones[zone].flags |= DEFZONEF_HIDDEN;
        const char *name = NULL;
        if (inside_sounds)
        {
            if (strlen(init.sound_names_a[9]))
                name = init.sound_names_a[9];
        }
        else
        {
            if (strlen(init.sound_names_b[9]))
                name = init.sound_names_b[9];
        }
        callback_BG(callback_context, zone, dir, name);
    }
}

// A hit's damage to the body and to the engine (PS2 name)
// FUNCTION: GAME 0x4d6720
void C_Vehicle::DamageVehicle(float damage)
{
    if (damage > motor_min_force && !(damage_flags & VEHDAMAGEF_MOTOR))
    {
        motor_energy -= (damage - (motor_absorb_pct * .01f) * damage) / motor_full_force * motor_max_energy;
        if (motor_energy < 0.0f)
            motor_energy = 0.0f;
        damage_flags |= VEHDAMAGEF_MOTOR;
        motor_power_factor = (motor_energy / motor_max_energy) * (1.0f - motor_min_power_factor) + motor_min_power_factor;
    }
    if (motor_energy <= 0.0f)
        engine_stalled = true;
    if (damage > gearbox_min_force && !(damage_flags & VEHDAMAGEF_GEARBOX))
    {
        gearbox_energy -= (damage - (gearbox_absorb_pct * .01f) * damage) / gearbox_full_force * gearbox_max_energy;
        if (gearbox_energy < 0.0f)
            gearbox_energy = 0.0f;
        damage_flags |= VEHDAMAGEF_GEARBOX;
    }
}

// Turns the AXIS frames (the axles the wheels hang on) to reach their wheels: each side axle's z axis from its wheel's
// frame to the axle's place, the middle axle's between its two, and the wheel frames of the single ones to its
// direction
// FUNCTION: GAME 0x4d6840
void C_Vehicle::UpdateAxis()
{
    int i;
    if ((old_detail_flags & VEHDETAIL_AXLES) != (detail_flags & VEHDETAIL_AXLES))
    {
        if (detail_flags & VEHDETAIL_AXLES)
        {
            for (i = side_axles.size(); i--;)
                side_axles[i].frame->SetOn(true);
            for (i = middle_axles.size(); i--;)
                middle_axles[i].frame->SetOn(true);
        }
        else
        {
            for (i = side_axles.size(); i--;)
                side_axles[i].frame->SetOn(false);
            for (i = middle_axles.size(); i--;)
                middle_axles[i].frame->SetOn(false);
        }
    }
    if (detail_flags & VEHDETAIL_AXLES)
    {
        for (i = side_axles.size(); i--;)
        {
            int w;
            if (side_axles[i].left)
                w = side_axles[i].index * 2;
            else
                w = side_axles[i].index * 2 + 1;
            S_vector d = wheels[w]->frame->GetPos() * wheels[w]->parent->GetLocalMatrix() + side_axles[i].pos -
                side_axles[i].frame->GetPos();
            S_vector scale(1.0f, 1.0f, d.Magnitude());
            side_axles[i].frame->SetScale(scale);
            d.Normalize();
            side_axles[i].frame->SetDir(d, 0.0f);
            if (side_axles[i].single)
            {
                if (side_axles[i].left)
                {
                    S_vector up = d.Cross(S_vector(0.0f, 0.0f, 1.0f));
                    wheels[w]->parent->SetDir1(wheels[w]->parent->GetDir(), up);
                }
                else
                {
                    S_vector up = d.Cross(S_vector(0.0f, 0.0f, -1.0f));
                    wheels[w]->parent->SetDir1(wheels[w]->parent->GetDir(), up);
                }
            }
        }
        for (i = middle_axles.size(); i--;)
        {
            int w = middle_axles[i].index * 2;
            S_vector p = middle_axles[i].pos;
            p.x = -p.x;
            S_vector a = p + wheels[w + 1]->frame->GetPos() * wheels[w + 1]->parent->GetLocalMatrix();
            S_vector b;
            b = wheels[w]->frame->GetPos() * wheels[w]->parent->GetLocalMatrix() + middle_axles[i].pos;
            S_vector s = b - a;
            S_vector d = wheels[w]->parent->GetPos() - wheels[w + 1]->parent->GetPos();
            middle_axles[i].frame->SetPos(a);
            s.z = s.Magnitude();
            s.x = 1.0f;
            s.y = 1.0f;
            middle_axles[i].frame->SetScale(s);
            d.Normalize();
            middle_axles[i].frame->SetDir(d, 0.0f);
            if (middle_axles[i].single)
            {
                S_vector z(0.0f, 0.0f, 1.0f);
                S_vector up = d.Cross(z);
                wheels[w]->parent->SetDir1(wheels[w]->parent->GetDir(), up);
                S_vector up2 = d.Cross(z);
                wheels[w + 1]->parent->SetDir1(wheels[w + 1]->parent->GetDir(), up2);
            }
        }
    }
}

// FUNCTION: GAME 0x4d7750
void C_Vehicle::DoDoors(float time)
{
    for (int s = seats.size(); s--;)
    {
        S_DOOR *door = seats[s].door;
        if (door && (door->flags & DOORF_MOVING))
        {
            if (door->angle < door->target_angle)
            {
                if (door->angle < .0001f)
                    DoorSnd(s, true);
                door->angle += time * door->open_speed;
                if (door->angle > door->target_angle)
                {
                    door->flags &= ~DOORF_MOVING;
                    door->angle = door->target_angle;
                }
            }
            else
            {
                door->angle -= time * door->open_speed;
                if (door->angle <= door->target_angle)
                {
                    door->flags &= ~DOORF_MOVING;
                    door->angle = door->target_angle;
                    DoorSnd(s, false);
                }
            }
            S_quat q;
            if (door->pos.x < 0.0f)
            {
                if ((door->flags & DOORF_I) && !(door->flags & DOORF_BACK))
                    q.Make(S_vector(0.0f, 1.0f, 0.0f), door->angle);
                else
                    q.Make(S_vector(0.0f, 1.0f, 0.0f), -door->angle);
            }
            else
            {
                if ((door->flags & DOORF_I) && !(door->flags & DOORF_BACK))
                    q.Make(S_vector(0.0f, 1.0f, 0.0f), -door->angle);
                else
                    q.Make(S_vector(0.0f, 1.0f, 0.0f), door->angle);
            }
            q *= door->rot;
            door->frame->SetRot(q);
            door->frame->Update();
        }
    }
}

// FUNCTION: GAME 0x4d7a80
void C_Vehicle::OpenWindow(int seat, bool open)
{
    S_DOOR *door = seats[seat].door;
    if (door && door->window && door->window_open != open)
    {
        door->window_open = open;
        seats[seat].door->window_moving = true;
    }
}

// FUNCTION: GAME 0x4d7ad0
void C_Vehicle::DoWindows(float time)
{
    for (int s = seats.size(); s--;)
    {
        S_DOOR *door = seats[s].door;
        if (door && door->window_moving && !(deform_zones[door->window_zone].flags & DEFZONEF_HIDDEN))
        {
            float step = time * door->window_speed;
            if (door->window_open)
            {
                door->window_pos_2.y -= step;
                if (door->window_pos_2.y < door->window_pos_2.z)
                {
                    door->window_pos_2.y = door->window_pos_2.z;
                    door->window_moving = false;
                    door->window->SetOn(false);
                }
                else
                {
                    float f = (door->window_pos_2.y - door->window_pos_2.z) * 2.0f;
                    if (door->window_pos.x <= 0.0f)
                        door->window_pos_2.x = door->window_pos.x - (1.0f - f) * .1f;
                    else
                        door->window_pos_2.x = door->window_pos.x + (1.0f - f) * .1f;
                }
            }
            else
            {
                door->window_pos_2.y += step;
                door->window->SetOn(true);
                float f = (door->window_pos_2.y - door->window_pos_2.z) * 2.0f;
                if (door->window_pos.x <= 0.0f)
                    door->window_pos_2.x = door->window_pos.x - (1.0f - f) * .1f;
                else
                    door->window_pos_2.x = door->window_pos.x + (1.0f - f) * .1f;
                if (door->window_pos_2.y > door->window_pos.y)
                {
                    door->window_pos_2.x = door->window_pos.x;
                    door->window_pos_2.y = door->window_pos.y;
                    door->window_moving = false;
                }
            }
            door->window->SetPos(door->window_pos_2.x, door->window_pos_2.y, door->window_pos.z);
            door->window->Update();
        }
    }
}

// FUNCTION: GAME 0x4d7c80
bool C_Vehicle::IsWindowOpen(int seat)
{
    S_DOOR *door = seats[seat].door;
    if (door && door->window && !door->window_open && !(deform_zones[door->window_zone].flags & DEFZONEF_HIDDEN))
        return false;
    return true;
}

// FUNCTION: GAME 0x4d7cd0
void C_Vehicle::DoLights(float time)
{
    int i;
    if (detail_flags & VEHDETAIL_LIGHTS || old_detail_flags & VEHDETAIL_LIGHTS)
    {
        flash_timer += time;
        if (lights & VLIGHT_LIGHT)
        {
            if (flash_timer > flash_period)
            {
                flash_timer = 0.0f;
                if (lights & VLIGHT_FLASH)
                    lights &= ~VLIGHT_FLASH;
                else
                    lights |= VLIGHT_FLASH;
            }
            // VC6 tests the full mask at 0x4d7d49 when the result is an int.
            int flashing = (lights & VLIGHT_FLASH) != 0;
            if (flashing)
            {
                lights &= ~VLIGHT_LIGHT_R;
                lights |= VLIGHT_LIGHT_L;
            }
            else
            {
                lights &= ~VLIGHT_LIGHT_L;
                lights |= VLIGHT_LIGHT_R;
            }
        }
        else if (old_lights & VLIGHT_LIGHT)
            lights &= ~(VLIGHT_LIGHT_L | VLIGHT_LIGHT_R);
        blink_timer += time;
        if (lights & VLIGHT_BLINK)
        {
            if (blink_timer >= blink_on_time)
            {
                blink_timer = 0.0f;
                lights &= ~VLIGHT_BLINK;
            }
        }
        else if (blink_timer >= blink_off_time)
        {
            blink_timer = 0.0f;
            lights |= VLIGHT_BLINK;
        }
        if (lights & VLIGHT_REVERSE_AUTO)
        {
            if (gear < 0)
                lights |= VLIGHT_REVERSE;
            else
                lights &= ~VLIGHT_REVERSE;
        }
        if (lights & VLIGHT_BRAKE_AUTO)
        {
            if (brake_value > 0.0f)
                lights |= VLIGHT_BRAKE;
            else
                lights &= ~VLIGHT_BRAKE;
        }
        if (lights & VLIGHT_INDICATOR_AUTO)
        {
            if (fabs(steer) > indicator_steer_min)
            {
                if (steer > 0.0f)
                    lights = (lights & ~VLIGHT_INDICATOR_L) | VLIGHT_INDICATOR_R;
                else
                    lights = (lights & ~VLIGHT_INDICATOR_R) | VLIGHT_INDICATOR_L;
            }
            else
                lights &= ~(VLIGHT_INDICATOR_L | VLIGHT_INDICATOR_R);
        }
        for (i = light_projectors.size(); i--;)
            light_projectors[i].flags &= ~LPROJF_PLACED;
        for (i = lamps.size(); i--;)
        {
            switch (lamps[i].type)
            {
            case LIGHTTYPE_INDICATOR_L:
                if ((lights & VLIGHT_INDICATOR_L) && (lights & VLIGHT_BLINK) && !(lamps[i].flags & LIGHTF_BROKEN) &&
                    (detail_flags & VEHDETAIL_LIGHTS))
                {
                    if (lamps[i].billboard)
                        lamps[i].billboard->SetOn(true);
                    if (lights & VLIGHT_PROJECTOR_INDICATOR)
                    {
                        if (lamps[i].projector)
                        {
                            if (detail_flags & VEHDETAIL_PROJECTORS)
                            {
                                if (lamps[i].projector->GetParent() != model_sector)
                                    lamps[i].projector->LinkTo(model_sector, 0);
                                if (lamps[i].flags & LIGHTF_SPECIAL_PROJECTOR)
                                {
                                    light_projectors[lamps[i].projector_index].flags |= LPROJF_PLACED;
                                    lamps[i].projector->SetPos(
                                        light_projectors[lamps[i].projector_index].frame->GetWorldPos());
                                    lamps[i].projector->SetDir(
                                        light_projectors[lamps[i].projector_index].frame->GetWorldDirYZX(), 0.0f);
                                }
                                else
                                {
                                    lamps[i].projector->SetPos(lamps[i].frame->GetWorldPos());
                                    lamps[i].projector->SetDir(lamps[i].frame->GetWorldDir(), 0.0f);
                                }
                                lamps[i].projector->SetOn(true);
                                lamps[i].projector->Update();
                            }
                            else if (lamps[i].flags & LIGHTF_SPECIAL_PROJECTOR)
                            {
                                if (!(light_projectors[lamps[i].projector_index].flags & LPROJF_PLACED))
                                    lamps[i].projector->SetOn(false);
                            }
                            else
                                lamps[i].projector->SetOn(false);
                            if (detail_flags & VEHDETAIL_PROJECTOR_LIGHTS)
                            {
                                if (lamps[i].projector_light->GetParent() != model_sector)
                                    lamps[i].projector_light->LinkTo(model_sector, 0);
                                if (lamps[i].flags & LIGHTF_SPECIAL_PROJECTOR)
                                {
                                    light_projectors[lamps[i].projector_index].flags |= LPROJF_PLACED;
                                    lamps[i].projector_light->SetPos(
                                        light_projectors[lamps[i].projector_index].frame->GetWorldPos());
                                    lamps[i].projector_light->SetDir(
                                        light_projectors[lamps[i].projector_index].frame->GetWorldDir(), 0.0f);
                                }
                                else
                                {
                                    lamps[i].projector_light->SetPos(lamps[i].frame->GetWorldPos());
                                    lamps[i].projector_light->SetDir(lamps[i].frame->GetWorldDir(), 0.0f);
                                }
                                lamps[i].projector_light->SetOn(true);
                                lamps[i].projector_light->Update();
                            }
                            else if (lamps[i].projector)
                            {
                                if (lamps[i].flags & LIGHTF_SPECIAL_PROJECTOR)
                                {
                                    if (!(light_projectors[lamps[i].projector_index].flags & LPROJF_PLACED))
                                        lamps[i].projector->SetOn(false);
                                }
                                else
                                    lamps[i].projector->SetOn(false);
                            }
                        }
                    }
                }
                else
                {
                    if (lamps[i].billboard)
                        lamps[i].billboard->SetOn(false);
                    if (lamps[i].projector)
                    {
                        if (lamps[i].flags & LIGHTF_SPECIAL_PROJECTOR)
                        {
                            if (!(light_projectors[lamps[i].projector_index].flags & LPROJF_PLACED))
                            {
                                lamps[i].projector->SetOn(false);
                                lamps[i].projector_light->SetOn(false);
                            }
                        }
                        else
                        {
                            lamps[i].projector->SetOn(false);
                            lamps[i].projector_light->SetOn(false);
                        }
                    }
                }
                break;
            case LIGHTTYPE_INDICATOR_R:
                if ((lights & VLIGHT_INDICATOR_R) && (lights & VLIGHT_BLINK) && !(lamps[i].flags & LIGHTF_BROKEN) &&
                    (detail_flags & VEHDETAIL_LIGHTS))
                {
                    if (lamps[i].billboard)
                        lamps[i].billboard->SetOn(true);
                    if (lights & VLIGHT_PROJECTOR_INDICATOR)
                    {
                        if (lamps[i].projector)
                        {
                            if (detail_flags & VEHDETAIL_PROJECTORS)
                            {
                                if (lamps[i].projector->GetParent() != model_sector)
                                    lamps[i].projector->LinkTo(model_sector, 0);
                                if (lamps[i].flags & LIGHTF_SPECIAL_PROJECTOR)
                                {
                                    light_projectors[lamps[i].projector_index].flags |= LPROJF_PLACED;
                                    lamps[i].projector->SetPos(
                                        light_projectors[lamps[i].projector_index].frame->GetWorldPos());
                                    lamps[i].projector->SetDir(
                                        light_projectors[lamps[i].projector_index].frame->GetWorldDir(), 0.0f);
                                }
                                else
                                {
                                    lamps[i].projector->SetPos(lamps[i].frame->GetWorldPos());
                                    lamps[i].projector->SetDir(lamps[i].frame->GetWorldDir(), 0.0f);
                                }
                                lamps[i].projector->SetOn(true);
                                lamps[i].projector->Update();
                            }
                            else if (lamps[i].flags & LIGHTF_SPECIAL_PROJECTOR)
                            {
                                if (!(light_projectors[lamps[i].projector_index].flags & LPROJF_PLACED))
                                    lamps[i].projector->SetOn(false);
                            }
                            else
                                lamps[i].projector->SetOn(false);
                            if (detail_flags & VEHDETAIL_PROJECTOR_LIGHTS)
                            {
                                if (lamps[i].projector_light->GetParent() != model_sector)
                                    lamps[i].projector_light->LinkTo(model_sector, 0);
                                if (lamps[i].flags & LIGHTF_SPECIAL_PROJECTOR)
                                {
                                    light_projectors[lamps[i].projector_index].flags |= LPROJF_PLACED;
                                    lamps[i].projector_light->SetPos(
                                        light_projectors[lamps[i].projector_index].frame->GetWorldPos());
                                    lamps[i].projector_light->SetDir(
                                        light_projectors[lamps[i].projector_index].frame->GetWorldDir(), 0.0f);
                                }
                                else
                                {
                                    lamps[i].projector_light->SetPos(lamps[i].frame->GetWorldPos());
                                    lamps[i].projector_light->SetDir(lamps[i].frame->GetWorldDir(), 0.0f);
                                }
                                lamps[i].projector_light->SetOn(true);
                                lamps[i].projector_light->Update();
                            }
                            else if (lamps[i].projector)
                            {
                                if (lamps[i].flags & LIGHTF_SPECIAL_PROJECTOR)
                                {
                                    if (!(light_projectors[lamps[i].projector_index].flags & LPROJF_PLACED))
                                        lamps[i].projector->SetOn(false);
                                }
                                else
                                    lamps[i].projector->SetOn(false);
                            }
                        }
                    }
                }
                else
                {
                    if (lamps[i].billboard)
                        lamps[i].billboard->SetOn(false);
                    if (lamps[i].projector)
                    {
                        if (lamps[i].flags & LIGHTF_SPECIAL_PROJECTOR)
                        {
                            if (!(light_projectors[lamps[i].projector_index].flags & LPROJF_PLACED))
                            {
                                lamps[i].projector->SetOn(false);
                                lamps[i].projector_light->SetOn(false);
                            }
                        }
                        else
                        {
                            lamps[i].projector->SetOn(false);
                            lamps[i].projector_light->SetOn(false);
                        }
                    }
                }
                break;
            case LIGHTTYPE_BACK_INDICATOR_L:
                if (lights & VLIGHT_INDICATOR_L)
                {
                    if ((lights & VLIGHT_BLINK) && !(lamps[i].flags & LIGHTF_BROKEN) &&
                        (detail_flags & VEHDETAIL_LIGHTS))
                    {
                        if (lamps[i].billboard)
                            lamps[i].billboard->SetOn(true);
                        if (lights & VLIGHT_PROJECTOR_BACK_INDICATOR)
                        {
                            if (lamps[i].projector)
                            {
                                if (detail_flags & VEHDETAIL_PROJECTORS)
                                {
                                    if (lamps[i].projector->GetParent() != model_sector)
                                        lamps[i].projector->LinkTo(model_sector, 0);
                                    if (lamps[i].flags & LIGHTF_SPECIAL_PROJECTOR)
                                    {
                                        light_projectors[lamps[i].projector_index].flags |= LPROJF_PLACED;
                                        lamps[i].projector->SetPos(
                                            light_projectors[lamps[i].projector_index].frame->GetWorldPos());
                                        lamps[i].projector->SetDir(
                                            light_projectors[lamps[i].projector_index].frame->GetWorldDir(), 0.0f);
                                    }
                                    else
                                    {
                                        lamps[i].projector->SetPos(lamps[i].frame->GetWorldPos());
                                        lamps[i].projector->SetDir(lamps[i].frame->GetWorldDir(), 0.0f);
                                    }
                                    lamps[i].projector->SetOn(true);
                                    lamps[i].projector->Update();
                                }
                                else if (lamps[i].projector)
                                {
                                    if (lamps[i].flags & LIGHTF_SPECIAL_PROJECTOR)
                                    {
                                        if (!(light_projectors[lamps[i].projector_index].flags & LPROJF_PLACED))
                                            lamps[i].projector->SetOn(false);
                                    }
                                    else
                                        lamps[i].projector->SetOn(false);
                                }
                                if (detail_flags & VEHDETAIL_PROJECTOR_LIGHTS)
                                {
                                    if (lamps[i].projector_light->GetParent() != model_sector)
                                        lamps[i].projector_light->LinkTo(model_sector, 0);
                                    if (lamps[i].flags & LIGHTF_SPECIAL_PROJECTOR)
                                    {
                                        // Keep these lookups inline. With operator[] VC6 changes the two rear-left
                                        // direction sums at 0x4d98f8 and 0x4d9b3b, changing their rounded results.
                                        light_projectors.begin()[lamps[i].projector_index].flags |= LPROJF_PLACED;
                                        lamps[i].projector_light->SetPos(
                                            light_projectors.begin()[lamps[i].projector_index].frame->GetWorldPos());
                                        lamps[i].projector_light->SetDir(
                                            light_projectors.begin()[lamps[i].projector_index].frame->GetWorldDir(), 0.0f);
                                    }
                                    else
                                    {
                                        lamps[i].projector_light->SetPos(lamps[i].frame->GetWorldPos());
                                        lamps[i].projector_light->SetDir(lamps[i].frame->GetWorldDir(), 0.0f);
                                    }
                                    lamps[i].projector_light->SetOn(true);
                                    lamps[i].projector_light->Update();
                                }
                                else if (lamps[i].projector)
                                {
                                    if (lamps[i].flags & LIGHTF_SPECIAL_PROJECTOR)
                                    {
                                        if (!(light_projectors[lamps[i].projector_index].flags & LPROJF_PLACED))
                                            lamps[i].projector->SetOn(false);
                                    }
                                    else
                                        lamps[i].projector->SetOn(false);
                                }
                            }
                        }
                    }
                    else
                    {
                        if (lamps[i].billboard)
                            lamps[i].billboard->SetOn(false);
                        if (lamps[i].projector)
                        {
                            if (lamps[i].flags & LIGHTF_SPECIAL_PROJECTOR)
                            {
                                if (!(light_projectors[lamps[i].projector_index].flags & LPROJF_PLACED))
                                {
                                    lamps[i].projector->SetOn(false);
                                    lamps[i].projector_light->SetOn(false);
                                }
                            }
                            else
                            {
                                lamps[i].projector->SetOn(false);
                                lamps[i].projector_light->SetOn(false);
                            }
                        }
                    }
                }
                else if ((lights & VLIGHT_BRAKE) && !(lamps[i].flags & LIGHTF_BROKEN) &&
                         (detail_flags & VEHDETAIL_LIGHTS))
                {
                    if (lamps[i].billboard)
                        lamps[i].billboard->SetOn(true);
                    if (lights & VLIGHT_PROJECTOR_BACK_INDICATOR)
                    {
                        if (lamps[i].projector)
                        {
                            if (detail_flags & VEHDETAIL_PROJECTORS)
                            {
                                if (lamps[i].projector->GetParent() != model_sector)
                                    lamps[i].projector->LinkTo(model_sector, 0);
                                if (lamps[i].flags & LIGHTF_SPECIAL_PROJECTOR)
                                {
                                    light_projectors[lamps[i].projector_index].flags |= LPROJF_PLACED;
                                    lamps[i].projector->SetPos(
                                        light_projectors[lamps[i].projector_index].frame->GetWorldPos());
                                    lamps[i].projector->SetDir(
                                        light_projectors[lamps[i].projector_index].frame->GetWorldDir(), 0.0f);
                                }
                                else
                                {
                                    lamps[i].projector->SetPos(lamps[i].frame->GetWorldPos());
                                    lamps[i].projector->SetDir(lamps[i].frame->GetWorldDir(), 0.0f);
                                }
                                lamps[i].projector->SetOn(true);
                                lamps[i].projector->Update();
                            }
                            else if (lamps[i].projector)
                            {
                                if (lamps[i].flags & LIGHTF_SPECIAL_PROJECTOR)
                                {
                                    if (!(light_projectors[lamps[i].projector_index].flags & LPROJF_PLACED))
                                        lamps[i].projector->SetOn(false);
                                }
                                else
                                    lamps[i].projector->SetOn(false);
                            }
                            if (detail_flags & VEHDETAIL_PROJECTOR_LIGHTS)
                            {
                                if (lamps[i].projector_light->GetParent() != model_sector)
                                    lamps[i].projector_light->LinkTo(model_sector, 0);
                                if (lamps[i].flags & LIGHTF_SPECIAL_PROJECTOR)
                                {
                                    light_projectors[lamps[i].projector_index].flags |= LPROJF_PLACED;
                                    lamps[i].projector_light->SetPos(
                                        light_projectors[lamps[i].projector_index].frame->GetWorldPos());
                                    lamps[i].projector_light->SetDir(
                                        light_projectors[lamps[i].projector_index].frame->GetWorldDir(), 0.0f);
                                }
                                else
                                {
                                    lamps[i].projector_light->SetPos(lamps[i].frame->GetWorldPos());
                                    lamps[i].projector_light->SetDir(lamps[i].frame->GetWorldDir(), 0.0f);
                                }
                                lamps[i].projector_light->SetOn(true);
                                lamps[i].projector_light->Update();
                            }
                            else if (lamps[i].projector)
                            {
                                if (lamps[i].flags & LIGHTF_SPECIAL_PROJECTOR)
                                {
                                    if (!(light_projectors[lamps[i].projector_index].flags & LPROJF_PLACED))
                                        lamps[i].projector->SetOn(false);
                                }
                                else
                                    lamps[i].projector->SetOn(false);
                            }
                        }
                    }
                }
                else
                {
                    if (lamps[i].billboard)
                        lamps[i].billboard->SetOn(false);
                    if (lamps[i].projector)
                    {
                        if (lamps[i].flags & LIGHTF_SPECIAL_PROJECTOR)
                        {
                            if (!(light_projectors[lamps[i].projector_index].flags & LPROJF_PLACED))
                            {
                                lamps[i].projector->SetOn(false);
                                lamps[i].projector_light->SetOn(false);
                            }
                        }
                        else
                        {
                            lamps[i].projector->SetOn(false);
                            lamps[i].projector_light->SetOn(false);
                        }
                    }
                }
                break;
            case LIGHTTYPE_BACK_INDICATOR_R:
                if (lights & VLIGHT_INDICATOR_R)
                {
                    if ((lights & VLIGHT_BLINK) && !(lamps[i].flags & LIGHTF_BROKEN) &&
                        (detail_flags & VEHDETAIL_LIGHTS))
                    {
                        if (lamps[i].billboard)
                            lamps[i].billboard->SetOn(true);
                        if (lights & VLIGHT_PROJECTOR_BACK_INDICATOR)
                        {
                            if (lamps[i].projector)
                            {
                                if (detail_flags & VEHDETAIL_PROJECTORS)
                                {
                                    if (lamps[i].projector->GetParent() != model_sector)
                                        lamps[i].projector->LinkTo(model_sector, 0);
                                    if (lamps[i].flags & LIGHTF_SPECIAL_PROJECTOR)
                                    {
                                        light_projectors[lamps[i].projector_index].flags |= LPROJF_PLACED;
                                        lamps[i].projector->SetPos(
                                            light_projectors[lamps[i].projector_index].frame->GetWorldPos());
                                        lamps[i].projector->SetDir(
                                            light_projectors[lamps[i].projector_index].frame->GetWorldDir(), 0.0f);
                                    }
                                    else
                                    {
                                        lamps[i].projector->SetPos(lamps[i].frame->GetWorldPos());
                                        lamps[i].projector->SetDir(lamps[i].frame->GetWorldDir(), 0.0f);
                                    }
                                    lamps[i].projector->SetOn(true);
                                    lamps[i].projector->Update();
                                }
                                else if (lamps[i].projector)
                                {
                                    if (lamps[i].flags & LIGHTF_SPECIAL_PROJECTOR)
                                    {
                                        if (!(light_projectors[lamps[i].projector_index].flags & LPROJF_PLACED))
                                            lamps[i].projector->SetOn(false);
                                    }
                                    else
                                        lamps[i].projector->SetOn(false);
                                }
                                if (detail_flags & VEHDETAIL_PROJECTOR_LIGHTS)
                                {
                                    if (lamps[i].projector_light->GetParent() != model_sector)
                                        lamps[i].projector_light->LinkTo(model_sector, 0);
                                    if (lamps[i].flags & LIGHTF_SPECIAL_PROJECTOR)
                                    {
                                        light_projectors[lamps[i].projector_index].flags |= LPROJF_PLACED;
                                        lamps[i].projector_light->SetPos(
                                            light_projectors[lamps[i].projector_index].frame->GetWorldPos());
                                        lamps[i].projector_light->SetDir(
                                            light_projectors[lamps[i].projector_index].frame->GetWorldDir(), 0.0f);
                                    }
                                    else
                                    {
                                        lamps[i].projector_light->SetPos(lamps[i].frame->GetWorldPos());
                                        lamps[i].projector_light->SetDir(lamps[i].frame->GetWorldDir(), 0.0f);
                                    }
                                    lamps[i].projector_light->SetOn(true);
                                    lamps[i].projector_light->Update();
                                }
                                else if (lamps[i].projector)
                                {
                                    if (lamps[i].flags & LIGHTF_SPECIAL_PROJECTOR)
                                    {
                                        if (!(light_projectors[lamps[i].projector_index].flags & LPROJF_PLACED))
                                            lamps[i].projector->SetOn(false);
                                    }
                                    else
                                        lamps[i].projector->SetOn(false);
                                }
                            }
                        }
                    }
                    else
                    {
                        if (lamps[i].billboard)
                            lamps[i].billboard->SetOn(false);
                        if (lamps[i].projector)
                        {
                            if (lamps[i].flags & LIGHTF_SPECIAL_PROJECTOR)
                            {
                                if (!(light_projectors[lamps[i].projector_index].flags & LPROJF_PLACED))
                                {
                                    lamps[i].projector->SetOn(false);
                                    lamps[i].projector_light->SetOn(false);
                                }
                            }
                            else
                            {
                                lamps[i].projector->SetOn(false);
                                lamps[i].projector_light->SetOn(false);
                            }
                        }
                    }
                }
                else if ((lights & VLIGHT_BRAKE) && !(lamps[i].flags & LIGHTF_BROKEN) &&
                         (detail_flags & VEHDETAIL_LIGHTS))
                {
                    if (lamps[i].billboard)
                        lamps[i].billboard->SetOn(true);
                    if (lights & VLIGHT_PROJECTOR_BACK_INDICATOR)
                    {
                        if (lamps[i].projector)
                        {
                            if (detail_flags & VEHDETAIL_PROJECTORS)
                            {
                                if (lamps[i].projector->GetParent() != model_sector)
                                    lamps[i].projector->LinkTo(model_sector, 0);
                                if (lamps[i].flags & LIGHTF_SPECIAL_PROJECTOR)
                                {
                                    light_projectors[lamps[i].projector_index].flags |= LPROJF_PLACED;
                                    lamps[i].projector->SetPos(
                                        light_projectors[lamps[i].projector_index].frame->GetWorldPos());
                                    lamps[i].projector->SetDir(
                                        light_projectors[lamps[i].projector_index].frame->GetWorldDir(), 0.0f);
                                }
                                else
                                {
                                    lamps[i].projector->SetPos(lamps[i].frame->GetWorldPos());
                                    lamps[i].projector->SetDir(lamps[i].frame->GetWorldDir(), 0.0f);
                                }
                                lamps[i].projector->SetOn(true);
                                lamps[i].projector->Update();
                            }
                            else if (lamps[i].projector)
                            {
                                if (lamps[i].flags & LIGHTF_SPECIAL_PROJECTOR)
                                {
                                    if (!(light_projectors[lamps[i].projector_index].flags & LPROJF_PLACED))
                                        lamps[i].projector->SetOn(false);
                                }
                                else
                                    lamps[i].projector->SetOn(false);
                            }
                            if (detail_flags & VEHDETAIL_PROJECTOR_LIGHTS)
                            {
                                if (lamps[i].projector_light->GetParent() != model_sector)
                                    lamps[i].projector_light->LinkTo(model_sector, 0);
                                if (lamps[i].flags & LIGHTF_SPECIAL_PROJECTOR)
                                {
                                    light_projectors[lamps[i].projector_index].flags |= LPROJF_PLACED;
                                    lamps[i].projector_light->SetPos(
                                        light_projectors[lamps[i].projector_index].frame->GetWorldPos());
                                    lamps[i].projector_light->SetDir(
                                        light_projectors[lamps[i].projector_index].frame->GetWorldDir(), 0.0f);
                                }
                                else
                                {
                                    lamps[i].projector_light->SetPos(lamps[i].frame->GetWorldPos());
                                    lamps[i].projector_light->SetDir(lamps[i].frame->GetWorldDir(), 0.0f);
                                }
                                lamps[i].projector_light->SetOn(true);
                                lamps[i].projector_light->Update();
                            }
                            else if (lamps[i].projector)
                            {
                                if (lamps[i].flags & LIGHTF_SPECIAL_PROJECTOR)
                                {
                                    if (!(light_projectors[lamps[i].projector_index].flags & LPROJF_PLACED))
                                        lamps[i].projector->SetOn(false);
                                }
                                else
                                    lamps[i].projector->SetOn(false);
                            }
                        }
                    }
                }
                else
                {
                    if (lamps[i].billboard)
                        lamps[i].billboard->SetOn(false);
                    if (lamps[i].projector)
                    {
                        if (lamps[i].flags & LIGHTF_SPECIAL_PROJECTOR)
                        {
                            if (!(light_projectors[lamps[i].projector_index].flags & LPROJF_PLACED))
                            {
                                lamps[i].projector->SetOn(false);
                                lamps[i].projector_light->SetOn(false);
                            }
                        }
                        else
                        {
                            lamps[i].projector->SetOn(false);
                            lamps[i].projector_light->SetOn(false);
                        }
                    }
                }
                break;
            case LIGHTTYPE_LIGHT_L:
                if ((lights & VLIGHT_LIGHT_L) && !(lamps[i].flags & LIGHTF_BROKEN) &&
                    (detail_flags & VEHDETAIL_LIGHTS))
                {
                    if (lamps[i].billboard)
                        lamps[i].billboard->SetOn(true);
                    if (lights & VLIGHT_PROJECTOR_LIGHT)
                    {
                        if (lamps[i].projector)
                        {
                            if (detail_flags & VEHDETAIL_PROJECTORS)
                            {
                                if (lamps[i].projector->GetParent() != model_sector)
                                    lamps[i].projector->LinkTo(model_sector, 0);
                                if (lamps[i].flags & LIGHTF_SPECIAL_PROJECTOR)
                                {
                                    light_projectors[lamps[i].projector_index].flags |= LPROJF_PLACED;
                                    lamps[i].projector->SetPos(
                                        light_projectors[lamps[i].projector_index].frame->GetWorldPos());
                                    lamps[i].projector->SetDir(
                                        light_projectors[lamps[i].projector_index].frame->GetWorldDir(), 0.0f);
                                }
                                else
                                {
                                    lamps[i].projector->SetPos(lamps[i].frame->GetWorldPos());
                                    lamps[i].projector->SetDir(lamps[i].frame->GetWorldDir(), 0.0f);
                                }
                                lamps[i].projector->SetOn(true);
                                lamps[i].projector->Update();
                            }
                            else if (lamps[i].projector)
                            {
                                if (lamps[i].flags & LIGHTF_SPECIAL_PROJECTOR)
                                {
                                    if (!(light_projectors[lamps[i].projector_index].flags & LPROJF_PLACED))
                                        lamps[i].projector->SetOn(false);
                                }
                                else
                                    lamps[i].projector->SetOn(false);
                            }
                            if (detail_flags & VEHDETAIL_PROJECTOR_LIGHTS)
                            {
                                if (lamps[i].projector_light->GetParent() != model_sector)
                                    lamps[i].projector_light->LinkTo(model_sector, 0);
                                if (lamps[i].flags & LIGHTF_SPECIAL_PROJECTOR)
                                {
                                    light_projectors[lamps[i].projector_index].flags |= LPROJF_PLACED;
                                    lamps[i].projector_light->SetPos(
                                        light_projectors[lamps[i].projector_index].frame->GetWorldPos());
                                    lamps[i].projector_light->SetDir(
                                        light_projectors[lamps[i].projector_index].frame->GetWorldDir(), 0.0f);
                                }
                                else
                                {
                                    lamps[i].projector_light->SetPos(lamps[i].frame->GetWorldPos());
                                    lamps[i].projector_light->SetDir(lamps[i].frame->GetWorldDir(), 0.0f);
                                }
                                lamps[i].projector_light->SetOn(true);
                                lamps[i].projector_light->Update();
                            }
                            else if (lamps[i].projector)
                            {
                                if (lamps[i].flags & LIGHTF_SPECIAL_PROJECTOR)
                                {
                                    if (!(light_projectors[lamps[i].projector_index].flags & LPROJF_PLACED))
                                        lamps[i].projector->SetOn(false);
                                }
                                else
                                    lamps[i].projector->SetOn(false);
                            }
                        }
                    }
                }
                else
                {
                    if (lamps[i].billboard)
                        lamps[i].billboard->SetOn(false);
                    if (lamps[i].projector)
                    {
                        if (lamps[i].flags & LIGHTF_SPECIAL_PROJECTOR)
                        {
                            if (!(light_projectors[lamps[i].projector_index].flags & LPROJF_PLACED))
                            {
                                lamps[i].projector->SetOn(false);
                                lamps[i].projector_light->SetOn(false);
                            }
                        }
                        else
                        {
                            lamps[i].projector->SetOn(false);
                            lamps[i].projector_light->SetOn(false);
                        }
                    }
                }
                break;
            case LIGHTTYPE_LIGHT_R:
                if ((lights & VLIGHT_LIGHT_R) && !(lamps[i].flags & LIGHTF_BROKEN) &&
                    (detail_flags & VEHDETAIL_LIGHTS))
                {
                    if (lamps[i].billboard)
                        lamps[i].billboard->SetOn(true);
                    if (lights & VLIGHT_PROJECTOR_LIGHT)
                    {
                        if (lamps[i].projector)
                        {
                            if (detail_flags & VEHDETAIL_PROJECTORS)
                            {
                                if (lamps[i].projector->GetParent() != model_sector)
                                    lamps[i].projector->LinkTo(model_sector, 0);
                                if (lamps[i].flags & LIGHTF_SPECIAL_PROJECTOR)
                                {
                                    light_projectors[lamps[i].projector_index].flags |= LPROJF_PLACED;
                                    lamps[i].projector->SetPos(
                                        light_projectors[lamps[i].projector_index].frame->GetWorldPos());
                                    lamps[i].projector->SetDir(
                                        light_projectors[lamps[i].projector_index].frame->GetWorldDir(), 0.0f);
                                }
                                else
                                {
                                    lamps[i].projector->SetPos(lamps[i].frame->GetWorldPos());
                                    lamps[i].projector->SetDir(lamps[i].frame->GetWorldDir(), 0.0f);
                                }
                                lamps[i].projector->SetOn(true);
                                lamps[i].projector->Update();
                            }
                            else if (lamps[i].projector)
                            {
                                if (lamps[i].flags & LIGHTF_SPECIAL_PROJECTOR)
                                {
                                    if (!(light_projectors[lamps[i].projector_index].flags & LPROJF_PLACED))
                                        lamps[i].projector->SetOn(false);
                                }
                                else
                                    lamps[i].projector->SetOn(false);
                            }
                            if (detail_flags & VEHDETAIL_PROJECTOR_LIGHTS)
                            {
                                if (lamps[i].projector_light->GetParent() != model_sector)
                                    lamps[i].projector_light->LinkTo(model_sector, 0);
                                if (lamps[i].flags & LIGHTF_SPECIAL_PROJECTOR)
                                {
                                    light_projectors[lamps[i].projector_index].flags |= LPROJF_PLACED;
                                    lamps[i].projector_light->SetPos(
                                        light_projectors[lamps[i].projector_index].frame->GetWorldPos());
                                    lamps[i].projector_light->SetDir(
                                        light_projectors[lamps[i].projector_index].frame->GetWorldDir(), 0.0f);
                                }
                                else
                                {
                                    lamps[i].projector_light->SetPos(lamps[i].frame->GetWorldPos());
                                    lamps[i].projector_light->SetDir(lamps[i].frame->GetWorldDir(), 0.0f);
                                }
                                lamps[i].projector_light->SetOn(true);
                                lamps[i].projector_light->Update();
                            }
                            else if (lamps[i].projector)
                            {
                                if (lamps[i].flags & LIGHTF_SPECIAL_PROJECTOR)
                                {
                                    if (!(light_projectors[lamps[i].projector_index].flags & LPROJF_PLACED))
                                        lamps[i].projector->SetOn(false);
                                }
                                else
                                    lamps[i].projector->SetOn(false);
                            }
                        }
                    }
                }
                else
                {
                    if (lamps[i].billboard)
                        lamps[i].billboard->SetOn(false);
                    if (lamps[i].projector)
                    {
                        if (lamps[i].flags & LIGHTF_SPECIAL_PROJECTOR)
                        {
                            if (!(light_projectors[lamps[i].projector_index].flags & LPROJF_PLACED))
                            {
                                lamps[i].projector->SetOn(false);
                                lamps[i].projector_light->SetOn(false);
                            }
                        }
                        else
                        {
                            lamps[i].projector->SetOn(false);
                            lamps[i].projector_light->SetOn(false);
                        }
                    }
                }
                break;
            case LIGHTTYPE_REAR:
                if ((lights & VLIGHT_MAIN) && !(lamps[i].flags & LIGHTF_BROKEN) && (detail_flags & VEHDETAIL_LIGHTS))
                {
                    if (lamps[i].billboard)
                        lamps[i].billboard->SetOn(true);
                    if (lights & VLIGHT_PROJECTOR_MAIN)
                    {
                        if (lamps[i].projector)
                        {
                            if (detail_flags & VEHDETAIL_PROJECTORS)
                            {
                                if (lamps[i].projector->GetParent() != model_sector)
                                    lamps[i].projector->LinkTo(model_sector, 0);
                                if (lamps[i].flags & LIGHTF_SPECIAL_PROJECTOR)
                                {
                                    light_projectors[lamps[i].projector_index].flags |= LPROJF_PLACED;
                                    lamps[i].projector->SetPos(
                                        light_projectors[lamps[i].projector_index].frame->GetWorldPos());
                                    lamps[i].projector->SetDir(
                                        light_projectors[lamps[i].projector_index].frame->GetWorldDir(), 0.0f);
                                }
                                else
                                {
                                    lamps[i].projector->SetPos(lamps[i].frame->GetWorldPos());
                                    lamps[i].projector->SetDir(lamps[i].frame->GetWorldDir(), 0.0f);
                                }
                                lamps[i].projector->SetOn(true);
                                lamps[i].projector->Update();
                            }
                            else if (lamps[i].projector)
                            {
                                if (lamps[i].flags & LIGHTF_SPECIAL_PROJECTOR)
                                {
                                    if (!(light_projectors[lamps[i].projector_index].flags & LPROJF_PLACED))
                                        lamps[i].projector->SetOn(false);
                                }
                                else
                                    lamps[i].projector->SetOn(false);
                            }
                            if (detail_flags & VEHDETAIL_PROJECTOR_LIGHTS)
                            {
                                if (lamps[i].projector_light->GetParent() != model_sector)
                                    lamps[i].projector_light->LinkTo(model_sector, 0);
                                if (lamps[i].flags & LIGHTF_SPECIAL_PROJECTOR)
                                {
                                    light_projectors[lamps[i].projector_index].flags |= LPROJF_PLACED;
                                    lamps[i].projector_light->SetPos(
                                        light_projectors[lamps[i].projector_index].frame->GetWorldPos());
                                    lamps[i].projector_light->SetDir(model_dir, 0.0f);
                                }
                                else
                                {
                                    lamps[i].projector_light->SetPos(lamps[i].frame->GetWorldPos());
                                    lamps[i].projector_light->SetDir(lamps[i].frame->GetWorldDir(), 0.0f);
                                }
                                lamps[i].projector_light->SetOn(true);
                                lamps[i].projector_light->Update();
                            }
                            else if (lamps[i].projector)
                            {
                                if (lamps[i].flags & LIGHTF_SPECIAL_PROJECTOR)
                                {
                                    if (!(light_projectors[lamps[i].projector_index].flags & LPROJF_PLACED))
                                        lamps[i].projector_light->SetOn(false);
                                }
                                else
                                    lamps[i].projector_light->SetOn(false);
                            }
                        }
                    }
                }
                else
                {
                    if (lamps[i].billboard)
                        lamps[i].billboard->SetOn(false);
                    if (lamps[i].projector)
                    {
                        if (lamps[i].flags & LIGHTF_SPECIAL_PROJECTOR)
                        {
                            if (!(light_projectors[lamps[i].projector_index].flags & LPROJF_PLACED))
                            {
                                lamps[i].projector->SetOn(false);
                                lamps[i].projector_light->SetOn(false);
                            }
                        }
                        else
                        {
                            lamps[i].projector->SetOn(false);
                            lamps[i].projector_light->SetOn(false);
                        }
                    }
                }
                break;
            case LIGHTTYPE_BRAKE:
                if ((lights & VLIGHT_BRAKE) && !(lamps[i].flags & LIGHTF_BROKEN) &&
                    (detail_flags & VEHDETAIL_LIGHTS))
                {
                    if (lamps[i].billboard)
                        lamps[i].billboard->SetOn(true);
                    if (lights & VLIGHT_PROJECTOR_BRAKE)
                    {
                        if (lamps[i].projector)
                        {
                            if (detail_flags & VEHDETAIL_PROJECTORS)
                            {
                                if (lamps[i].projector->GetParent() != model_sector)
                                    lamps[i].projector->LinkTo(model_sector, 0);
                                if (lamps[i].flags & LIGHTF_SPECIAL_PROJECTOR)
                                {
                                    light_projectors[lamps[i].projector_index].flags |= LPROJF_PLACED;
                                    lamps[i].projector->SetPos(
                                        light_projectors[lamps[i].projector_index].frame->GetWorldPos());
                                    lamps[i].projector->SetDir(
                                        light_projectors[lamps[i].projector_index].frame->GetWorldDir(), 0.0f);
                                }
                                else
                                {
                                    lamps[i].projector->SetPos(lamps[i].frame->GetWorldPos());
                                    lamps[i].projector->SetDir(lamps[i].frame->GetWorldDir(), 0.0f);
                                }
                                lamps[i].projector->SetOn(true);
                                lamps[i].projector->Update();
                            }
                            else if (lamps[i].projector)
                            {
                                if (lamps[i].flags & LIGHTF_SPECIAL_PROJECTOR)
                                {
                                    if (!(light_projectors[lamps[i].projector_index].flags & LPROJF_PLACED))
                                        lamps[i].projector->SetOn(false);
                                }
                                else
                                    lamps[i].projector->SetOn(false);
                            }
                            if (detail_flags & VEHDETAIL_PROJECTOR_LIGHTS)
                            {
                                if (lamps[i].projector_light->GetParent() != model_sector)
                                    lamps[i].projector_light->LinkTo(model_sector, 0);
                                if (lamps[i].flags & LIGHTF_SPECIAL_PROJECTOR)
                                {
                                    light_projectors[lamps[i].projector_index].flags |= LPROJF_PLACED;
                                    lamps[i].projector_light->SetPos(
                                        light_projectors[lamps[i].projector_index].frame->GetWorldPos());
                                    lamps[i].projector_light->SetDir(
                                        light_projectors[lamps[i].projector_index].frame->GetWorldDir(), 0.0f);
                                }
                                else
                                {
                                    lamps[i].projector_light->SetPos(lamps[i].frame->GetWorldPos());
                                    lamps[i].projector_light->SetDir(lamps[i].frame->GetWorldDir(), 0.0f);
                                }
                                lamps[i].projector_light->SetOn(true);
                                lamps[i].projector_light->Update();
                            }
                            else if (lamps[i].projector)
                            {
                                if (lamps[i].flags & LIGHTF_SPECIAL_PROJECTOR)
                                {
                                    if (!(light_projectors[lamps[i].projector_index].flags & LPROJF_PLACED))
                                        lamps[i].projector->SetOn(false);
                                }
                                else
                                    lamps[i].projector->SetOn(false);
                            }
                        }
                    }
                }
                else
                {
                    if (lamps[i].billboard)
                        lamps[i].billboard->SetOn(false);
                    if (lamps[i].projector)
                    {
                        if (lamps[i].flags & LIGHTF_SPECIAL_PROJECTOR)
                        {
                            if (!(light_projectors[lamps[i].projector_index].flags & LPROJF_PLACED))
                            {
                                lamps[i].projector->SetOn(false);
                                lamps[i].projector_light->SetOn(false);
                            }
                        }
                        else
                        {
                            lamps[i].projector->SetOn(false);
                            lamps[i].projector_light->SetOn(false);
                        }
                    }
                }
                break;
            case LIGHTTYPE_REVERSE:
                if ((lights & VLIGHT_REVERSE) && !(lamps[i].flags & LIGHTF_BROKEN) &&
                    (detail_flags & VEHDETAIL_LIGHTS))
                {
                    if (lamps[i].billboard)
                        lamps[i].billboard->SetOn(true);
                    if (lights & VLIGHT_PROJECTOR_REVERSE)
                    {
                        if (lamps[i].projector)
                        {
                            if (detail_flags & VEHDETAIL_PROJECTORS)
                            {
                                if (lamps[i].projector->GetParent() != model_sector)
                                    lamps[i].projector->LinkTo(model_sector, 0);
                                if (lamps[i].flags & LIGHTF_SPECIAL_PROJECTOR)
                                {
                                    light_projectors[lamps[i].projector_index].flags |= LPROJF_PLACED;
                                    lamps[i].projector->SetPos(
                                        light_projectors[lamps[i].projector_index].frame->GetWorldPos());
                                    lamps[i].projector->SetDir(
                                        light_projectors[lamps[i].projector_index].frame->GetWorldDir(), 0.0f);
                                }
                                else
                                {
                                    lamps[i].projector->SetPos(lamps[i].frame->GetWorldPos());
                                    lamps[i].projector->SetDir(lamps[i].frame->GetWorldDir(), 0.0f);
                                }
                                lamps[i].projector->SetOn(true);
                                lamps[i].projector->Update();
                            }
                            else if (lamps[i].projector)
                            {
                                if (lamps[i].flags & LIGHTF_SPECIAL_PROJECTOR)
                                {
                                    if (!(light_projectors[lamps[i].projector_index].flags & LPROJF_PLACED))
                                        lamps[i].projector->SetOn(false);
                                }
                                else
                                    lamps[i].projector->SetOn(false);
                            }
                            if (detail_flags & VEHDETAIL_PROJECTOR_LIGHTS)
                            {
                                if (lamps[i].projector_light->GetParent() != model_sector)
                                    lamps[i].projector_light->LinkTo(model_sector, 0);
                                if (lamps[i].flags & LIGHTF_SPECIAL_PROJECTOR)
                                {
                                    light_projectors[lamps[i].projector_index].flags |= LPROJF_PLACED;
                                    lamps[i].projector_light->SetPos(
                                        light_projectors[lamps[i].projector_index].frame->GetWorldPos());
                                    lamps[i].projector_light->SetDir(
                                        light_projectors[lamps[i].projector_index].frame->GetWorldDir(), 0.0f);
                                }
                                else
                                {
                                    lamps[i].projector_light->SetPos(lamps[i].frame->GetWorldPos());
                                    lamps[i].projector_light->SetDir(lamps[i].frame->GetWorldDir(), 0.0f);
                                }
                                lamps[i].projector_light->SetOn(true);
                                lamps[i].projector_light->Update();
                            }
                            else if (lamps[i].projector)
                            {
                                if (lamps[i].flags & LIGHTF_SPECIAL_PROJECTOR)
                                {
                                    if (!(light_projectors[lamps[i].projector_index].flags & LPROJF_PLACED))
                                        lamps[i].projector->SetOn(false);
                                }
                                else
                                    lamps[i].projector->SetOn(false);
                            }
                        }
                    }
                }
                else
                {
                    if (lamps[i].billboard)
                        lamps[i].billboard->SetOn(false);
                    if (lamps[i].projector)
                    {
                        if (lamps[i].flags & LIGHTF_SPECIAL_PROJECTOR)
                        {
                            if (!(light_projectors[lamps[i].projector_index].flags & LPROJF_PLACED))
                            {
                                lamps[i].projector->SetOn(false);
                                lamps[i].projector_light->SetOn(false);
                            }
                        }
                        else
                        {
                            lamps[i].projector->SetOn(false);
                            lamps[i].projector_light->SetOn(false);
                        }
                    }
                }
                break;
            }
            if (lamps[i].billboard)
                lamps[i].billboard->Update();
        }
        old_lights = lights;
    }
}

// The original copies the offsets into the mesh through the FPU, as an inline function's parameters are copied
// (as tshift.cpp's SetOffsets)
static inline void SetStripOffsets(float &dst_u, float &dst_v, float u, float v)
{
    dst_u = u;
    dst_v = v;
}

// Keep the lookup after SetDir. A frame callback can change the strip.
static __forceinline void OrientStrip(const std::vector<S_STRIP> &strips, int i, const S_vector &direction)
{
    strips[i].frame->SetDir(direction, 0.0f);
    strips[i].frame->Update();
}

// The left front offset and the two left directions call the vector constructor out of line.
// Keep the arithmetic inline and limit the depth only for the constructor.
static __forceinline S_vector StripOffset(const S_vector &a, const S_vector &b)
{
#pragma inline_depth(0)
    return S_vector(a.x + b.x, a.y + b.y, a.z + b.z);
#pragma inline_depth()
}

static __forceinline S_vector StripDifference(const S_vector &a, const S_vector &b)
{
#pragma inline_depth(0)
    return S_vector(a.x - b.x, a.y - b.y, a.z - b.z);
#pragma inline_depth()
}

// The PC stretches and turns a frame for each dynamic strip between the wheels, then scrolls its texture.
// Keep the endpoints together. Each pair shares one stack slot across all three cases on its side.
// FUNCTION: GAME 0x4dc170
void C_Vehicle::UpdateStrips(float time)
{
    int i;
    int j;
    for (i = strips_l.size(); i--;)
    {
        S_vector ends[2];
        if (strips_l[i].kind & STRIPF_DYNAMIC)
        {
            if (strips_l[i].kind & STRIPF_FRONT)
            {
                ends[0] = strips_l[i].frame->GetPos();
                ends[0].x = 0.0f;
                S_wheel *w = wheels[strips_l[i].number];
                float drop = -(w->radius + w->compression);
                ends[1] = StripOffset(w->pos, S_vector(0.0f, drop, 0.0f));
                ends[1].x = 0.0f;
#pragma inline_depth(0)
                const S_vector &separation =
                    S_vector(ends[0].x - ends[1].x, ends[0].y - ends[1].y, ends[0].z - ends[1].z);
#pragma inline_depth()
                strips_l[i].frame->SetScale(
                    S_vector(1.0f, 1.0f, separation.MagnitudeZYX() * (1.0f / strips_l[i].length)));
                ends[0] = StripDifference(ends[0], ends[1]);
                ends[0].Normalize();
                OrientStrip(strips_l, i, ends[0]);
            }
            else if (strips_l[i].kind & STRIPF_BACK)
            {
                ends[0] = strips_l[i].frame->GetPos();
                ends[0].x = 0.0f;
                S_wheel *w = wheels[strips_l[i].number];
                const float &drop = -(w->radius + w->compression);
                ends[1] = S_vector(w->pos.x, drop + w->pos.y, w->pos.z);
                ends[1].x = 0.0f;
                strips_l[i].frame->SetScale(
                    S_vector(1.0f, 1.0f, (ends[0] - ends[1]).MagnitudeStepwise() * (1.0f / strips_l[i].length)));
                ends[0] = StripDifference(ends[1], ends[0]);
                ends[0].Normalize();
                OrientStrip(strips_l, i, ends[0]);
            }
            else
            {
                S_wheel *w = wheels[strips_l[i].number];
                const float &drop = -(w->radius + w->compression);
                ends[0] = S_vector(w->pos.x, drop + w->pos.y, w->pos.z);
                ends[0].x = 0.0f;
                w = wheels[strips_l[i].number + 2];
                const float &next_drop = -(w->radius + w->compression);
                ends[1] = S_vector(w->pos.x, next_drop + w->pos.y, w->pos.z);
                ends[1].x = 0.0f;
                strips_l[i].frame->SetScale(
                    S_vector(1.0f, 1.0f, (ends[0] - ends[1]).Magnitude() * (1.0f / strips_l[i].length)));
                strips_l[i].frame->SetPos(S_vector(strips_l[i].frame->GetPos().x, ends[0].y, ends[0].z));
                ends[0] = ends[0] - ends[1];
                ends[0].NormalizeStepwiseYZX();
                OrientStrip(strips_l, i, ends[0]);
            }
        }
    }
    for (j = strips_r.size(); j--;)
    {
        S_vector ends[2];
        if (strips_r[j].kind & STRIPF_DYNAMIC)
        {
            if (strips_r[j].kind & STRIPF_FRONT)
            {
                ends[0] = strips_r[j].frame->GetPos();
                ends[0].x = 0.0f;
                S_wheel *w = wheels[strips_r[j].number];
                const float &drop = -(w->radius + w->compression);
                ends[1] = S_vector(w->pos.x, drop + w->pos.y, w->pos.z);
                ends[1].x = 0.0f;
                strips_r[j].frame->SetScale(
                    S_vector(1.0f, 1.0f, (ends[0] - ends[1]).Magnitude() * (1.0f / strips_r[j].length)));
                ends[0] = ends[0] - ends[1];
                ends[0].NormalizeStripXZY();
                OrientStrip(strips_r, j, ends[0]);
            }
            else if (strips_r[j].kind & STRIPF_BACK)
            {
                ends[0] = strips_r[j].frame->GetPos();
                ends[0].x = 0.0f;
                S_wheel *w = wheels[strips_r[j].number];
                const float &drop = -(w->radius + w->compression);
                ends[1] = S_vector(w->pos.x, drop + w->pos.y, w->pos.z);
                ends[1].x = 0.0f;
                strips_r[j].frame->SetScale(
                    S_vector(1.0f, 1.0f, (ends[0] - ends[1]).Magnitude() * (1.0f / strips_r[j].length)));
                ends[0] = ends[1] - ends[0];
                ends[0].NormalizeStripXZY();
                OrientStrip(strips_r, j, ends[0]);
            }
            else
            {
                S_wheel *w = wheels[strips_r[j].number];
                const float &drop = -(w->radius + w->compression);
                ends[0] = S_vector(w->pos.x, drop + w->pos.y, w->pos.z);
                ends[0].x = 0.0f;
                w = wheels[strips_r[j].number + 2];
                const float &next_drop = -(w->radius + w->compression);
                ends[1] = S_vector(w->pos.x, next_drop + w->pos.y, w->pos.z);
                ends[1].x = 0.0f;
                strips_r[j].frame->SetScale(
                    S_vector(1.0f, 1.0f, (ends[0] - ends[1]).Magnitude() * (1.0f / strips_r[j].length)));
                strips_r[j].frame->SetPos(S_vector(strips_r[j].frame->GetPos().x, ends[0].y, ends[0].z));
                ends[0] = ends[0] - ends[1];
                ends[0].NormalizeStripXZY();
                OrientStrip(strips_r, j, ends[0]);
            }
        }
    }
    if (strips_l.size())
    {
        strip_u_l += (rotations - min_rotations) / (max_rotations - min_rotations) * strip_speed * time;
        if (strip_u_l > 1.0f)
        {
            float f = floor(strip_u_l);
            strip_u_l -= f;
        }
        else if (strip_u_l < -1.0f)
        {
            float f = ceil(strip_u_l);
            strip_u_l -= f;
        }
        for (std::vector<S_STRIP>::iterator it = strips_l.begin(); it < strips_l.end(); it++)
        {
            I3D_frame *frame = (*it).frame;
            if (frame->GetType() == FRAME_VISUAL && ((I3D_visual *)frame)->GetVisualType() == I3D_VISUAL_OBJECT)
            {
                I3D_mesh_object *mesh = ((I3D_object *)frame)->GetMesh();
                if (mesh)
                    SetStripOffsets(mesh->u_ofs, mesh->v_ofs, strip_u_l, mesh->v_ofs);
            }
        }
    }
    if (strips_r.size())
    {
        strip_u_r += (rotations - min_rotations) / (max_rotations - min_rotations) * strip_speed * time;
        if (strip_u_r > 1.0f)
        {
            float f = floor(strip_u_r);
            strip_u_r -= f;
        }
        else if (strip_u_r < -1.0f)
        {
            float f = ceil(strip_u_r);
            strip_u_r -= f;
        }
        for (std::vector<S_STRIP>::iterator it = strips_r.begin(); it < strips_r.end(); it++)
        {
            I3D_frame *frame = (*it).frame;
            if (frame->GetType() == FRAME_VISUAL && ((I3D_visual *)frame)->GetVisualType() == I3D_VISUAL_OBJECT)
            {
                I3D_mesh_object *mesh = ((I3D_object *)frame)->GetMesh();
                if (mesh)
                    SetStripOffsets(mesh->u_ofs, mesh->v_ofs, strip_u_r, mesh->v_ofs);
            }
        }
    }
}

// UpdateMotorParticles inlines the scale but calls the vector constructor
// for the end color at 0x4dd964. Leave the start color on the ordinary path.
static __forceinline S_vector ScaleSmokeEndColor(const S_vector &v, const float &f)
{
#pragma inline_depth(0)
    return S_vector(v.x * f, v.y * f, v.z * f);
#pragma inline_depth()
}

// The engine's smoke: the emitter of the particle table's entry smoke_particle (or heavy_smoke_particle, where the
// table is longer)
// is lifted to the SMOKE_MOTOR dummy and given the velocity of that point; it runs once its emit time has passed. False
// where the table has the entry, whether or not it ran. The tests jump to one return: early returns change the code.
// FUNCTION: GAME 0x4dd7a0
bool C_Vehicle::UpdateMotorParticles(uint time)
{
    bool result = true;
    int index;
    if (!(detail_flags & VEHDETAIL_PARTICLES))
        return true;
    if (!(smoke_energy > motor_energy && smoke_max_speed > speed))
        goto done;
    index = smoke_particle;
    if (heavy_smoke_energy > motor_energy && heavy_smoke_particle && v_particle.size() > heavy_smoke_particle)
        index = heavy_smoke_particle;
    if (!(index > 0 && v_particle.size() > index))
        goto done;
    if (v_particle[index].emitor && model_rendered)
    {
        smoke_timer += time;
        if (smoke_timer >= v_particle[index].emitor->GetParam(PP_EMIT_TIME))
        {
            S_vector *color = (S_vector *)v_particle[index].emitor->GetParam(PP_COLOR);
            S_vector *color_end = (S_vector *)v_particle[index].emitor->GetParam(PP_COLOR_END);
            S_vector c = *color * lightness;
            v_particle[index].emitor->SetParam(PP_COLOR, (uint)&c);
            c = ScaleSmokeEndColor(*color_end, lightness);
            v_particle[index].emitor->SetParam(PP_COLOR_END, (uint)&c);
            v_particle[index].emitor->SetParam(PP_MAX_PARTICLES,
                smoke_timer / v_particle[index].emitor->GetParam(PP_EMIT_TIME));
            S_vector pos = smoke_pos * model_matrix;
            S_vector d = pos - world_pos;
            S_vector v = velocity - angular_velocity.Cross(d);
            S_vector v2 = v;
            S_vector v1 = v;
            v1 += v_particle[index].velocity;
            v2 *= .1f;
            v2 += v_particle[index].velocity_end;
            v_particle[index].emitor->SetParam(PP_VELOCITY_X, FloatBits(v1.x));
            v_particle[index].emitor->SetParam(PP_VELOCITY_Y, FloatBits(v1.y));
            v_particle[index].emitor->SetParam(PP_VELOCITY_Z, FloatBits(v1.z));
            v_particle[index].emitor->SetParam(PP_VELOCITY_END_X, FloatBits(v2.x));
            v_particle[index].emitor->SetParam(PP_VELOCITY_END_Y, FloatBits(v2.y));
            v_particle[index].emitor->SetParam(PP_VELOCITY_END_Z, FloatBits(v2.z));
            v_particle[index].emitor->SetPos(pos);
            scene->SetFrameSector(v_particle[index].emitor);
            v_particle[index].emitor->Update();
            v_particle[index].emitor->Tick(smoke_timer);
            smoke_timer = 0;
            v_particle[index].emitor->SetParam(PP_COLOR, (uint)color);
            v_particle[index].emitor->SetParam(PP_COLOR_END, (uint)color_end);
        }
    }
    result = false;
done:
    return result;
}

// FUNCTION: GAME 0x4ddc60
void C_Vehicle::UpdateSteeringWheels(float time)
{
    float k = 1.0f - speed / top_gear_speed;
    if (k < 0.0f)
        k = 0.0f;
    steer_max = (steer_max_slow - steer_max_fast) * k + steer_max_fast;
    if (!analog_steer)
    {
        float step;
        if (steer_target * steer < 0.0f || fabs(steer_target) < fabs(steer))
            step = (steer_back_speed_slow - steer_back_speed_fast) * k + steer_back_speed_fast;
        else
            step = (steer_speed_slow - steer_speed_fast) * k + steer_speed_fast;
        step *= time;
        if (fabs(steer_target - steer) > step)
        {
            if (steer_target > steer)
                steer += step;
            else
                steer -= step;
        }
        else
            steer = steer_target;
    }
    else
        steer = steer_target;
    steer_diff = fabs(steer) / steer_max_slow * steer_diff_max;
    for (int i = num_wheels; i--;)
    {
        S_wheel *wheel = wheels[i];
        if (wheel->flags & WHEELF_STEERED)
        {
            S_quat q;
            if (wheel->pos.z < empty_center_of_mass.z)
            {
                if (steer > 0.0f)
                {
                    if (i % 2 == 0)
                        q.Make(S_vector(0.0f, 1.0f, 0.0f), (steer - steer_diff) * wheel->steer_ratio);
                    else
                        q.Make(S_vector(0.0f, 1.0f, 0.0f), wheel->steer_ratio * steer);
                }
                else
                {
                    if (i % 2 == 0)
                        q.Make(S_vector(0.0f, 1.0f, 0.0f), wheel->steer_ratio * steer);
                    else
                        q.Make(S_vector(0.0f, 1.0f, 0.0f), (steer + steer_diff) * wheel->steer_ratio);
                }
            }
            else
            {
                if (steer > 0.0f)
                {
                    if (i % 2 == 0)
                        q.Make(S_vector(0.0f, 1.0f, 0.0f), -((steer - steer_diff) * wheel->steer_ratio));
                    else
                        q.Make(S_vector(0.0f, 1.0f, 0.0f), -(wheel->steer_ratio * steer));
                }
                else
                {
                    if (i % 2 == 0)
                        q.Make(S_vector(0.0f, 1.0f, 0.0f), -(wheel->steer_ratio * steer));
                    else
                        q.Make(S_vector(0.0f, 1.0f, 0.0f), -((steer + steer_diff) * wheel->steer_ratio));
                }
            }
            wheel->parent->SetRot(q);
        }
    }
}

// FUNCTION: GAME 0x4de020
void C_Vehicle::UpdateRotationWheels(float time)
{
    float k = 6.283185f / gear_ratios[gear] * rotations * time;
    for (int i = num_wheels; i--;)
    {
        S_wheel *wheel = wheels[i];
        if (!(wheel->flags & WHEELF_LOCKED) && !(wheel->flags & WHEELF_DROPPED_OUT))
        {
            S_quat q;
            if (!(wheel->flags & (WHEELF_DRIVE | WHEELF_STRIP)))
            {
                wheel->roll_angle = wheel->roll_angle - wheel->roll_travel.Dot(wheel->roll_dir) / wheel->radius;
                if (wheel->roll_angle > 6.283185f)
                    wheel->roll_angle -= 6.283185f;
                else if (wheel->roll_angle < 0.0f)
                    wheel->roll_angle += 6.283185f;
                q.Make(S_vector(1.0f, 0.0f, 0.0f), wheel->roll_angle);
            }
            else
            {
                if (wheel->flags & WHEELF_SPINNING)
                {
                    if (gear > 0)
                        wheel->roll_angle -= drive_wheel_radius / wheel->radius * k;
                    else if (gear == -1)
                        wheel->roll_angle += drive_wheel_radius / wheel->radius * k;
                }
                else
                {
                    float dist;
                    if (wheel->flags & WHEELF_COLLISION)
                        dist = wheel->roll_travel.Dot(wheel->roll_dir);
                    else
                        dist = wheel->roll_travel.Dot(model_dir);
                    wheel->roll_angle -= dist / wheel->radius;
                }
                if (wheel->roll_angle > 6.283185f)
                    wheel->roll_angle -= 6.283185f;
                else if (wheel->roll_angle < 0.0f)
                    wheel->roll_angle += 6.283185f;
                q.Make(S_vector(1.0f, 0.0f, 0.0f), wheel->roll_angle);
            }
            S_quat q2;
            q2.Make(wheel->frame->GetDir(), wheel->bend_angle);
            q *= q2;
            wheel->frame->SetRot(q);
        }
        wheel->roll_travel.Zero();
    }
}

// The wheels' dust and the like: for each wheel on the ground, the emitters of the material it rolls on (the material's
// first one while the wheel moves or slips, the second one above 3 m/s when the first one didn't run) are lifted to the
// wheel's contact point and given its velocity.
// FUNCTION: GAME 0x4de500
void C_Vehicle::UpdateWheelParticles(uint time)
{
    if (!(detail_flags & VEHDETAIL_PARTICLES))
        return;
    for (int i = num_wheels; i--;)
    {
        if (wheels[i]->flags & WHEELF_DROPPED_OUT)
            continue;
        if (!(wheels[i]->flags & WHEELF_COLLISION))
            continue;
        bool emitted = false;
        int part = v_materials[s_material_conv_tbl[wheels[i]->material]].wheel_particle;
        if (part && (wheels[i]->flags & (WHEELF_RECORDED_SKID | WHEELF_SPINNING | WHEELF_LOCKED)) &&
            v_particle.size() > part && v_particle[part].emitor &&
            (wheels[i]->ground_velocity.Magnitude2() > 1.0f || (wheels[i]->flags & WHEELF_SPINNING)))
        {
            emitted = true;
            wheels[i]->particle_timer += time;
            if (wheels[i]->particle_timer >= (float)v_particle[part].emitor->GetParam(PP_EMIT_TIME))
            {
                S_vector *color = (S_vector *)v_particle[part].emitor->GetParam(PP_COLOR);
                S_vector *color_end = (S_vector *)v_particle[part].emitor->GetParam(PP_COLOR_END);
                S_vector c = S_vector(color->x * lightness, color->y * lightness, color->z * lightness);
                v_particle[part].emitor->SetParam(PP_COLOR, (uint)&c);
                c = *color_end * lightness;
                v_particle[part].emitor->SetParam(PP_COLOR_END, (uint)&c);
                v_particle[part].emitor->SetParam(PP_MAX_PARTICLES,
                    (int)(wheels[i]->particle_timer / v_particle[part].emitor->GetParam(PP_EMIT_TIME)));
                S_vector v2 = wheels[i]->ground_velocity;
                S_vector v1 = wheels[i]->ground_velocity;
                v1 += v_particle[part].velocity;
                v2 *= .01f;
                v2 += v_particle[part].velocity_end;
                v_particle[part].emitor->SetParam(PP_VELOCITY_X, FloatBits(v1.x));
                v_particle[part].emitor->SetParam(PP_VELOCITY_Y, FloatBits(v1.y));
                v_particle[part].emitor->SetParam(PP_VELOCITY_Z, FloatBits(v1.z));
                v_particle[part].emitor->SetParam(PP_VELOCITY_END_X, FloatBits(v2.x));
                v_particle[part].emitor->SetParam(PP_VELOCITY_END_Y, FloatBits(v2.y));
                v_particle[part].emitor->SetParam(PP_VELOCITY_END_Z, FloatBits(v2.z));
                v_particle[part].emitor->SetPos(wheels[i]->contact_pos);
                scene->SetFrameSector(v_particle[part].emitor);
                v_particle[part].emitor->Update();
                v_particle[part].emitor->Tick((int)wheels[i]->particle_timer);
                wheels[i]->particle_timer = 0.0f;
                v_particle[part].emitor->SetParam(PP_COLOR, (uint)color);
                v_particle[part].emitor->SetParam(PP_COLOR_END, (uint)color_end);
            }
        }
        part = v_materials[s_material_conv_tbl[wheels[i]->material]].wheel_fast_particle;
        if (part && !emitted && speed > 3.0f && v_particle.size() > part && v_particle[part].emitor)
        {
            wheels[i]->particle_timer += time;
            if (wheels[i]->particle_timer >= (float)v_particle[part].emitor->GetParam(PP_EMIT_TIME))
            {
                S_vector *color = (S_vector *)v_particle[part].emitor->GetParam(PP_COLOR);
                S_vector *color_end = (S_vector *)v_particle[part].emitor->GetParam(PP_COLOR_END);
                S_vector c = S_vector(color->x * lightness, color->y * lightness, color->z * lightness);
                v_particle[part].emitor->SetParam(PP_COLOR, (uint)&c);
                c = *color_end * lightness;
                v_particle[part].emitor->SetParam(PP_COLOR_END, (uint)&c);
                v_particle[part].emitor->SetParam(PP_MAX_PARTICLES,
                    (int)(wheels[i]->particle_timer / v_particle[part].emitor->GetParam(PP_EMIT_TIME)));
                S_vector t = wheels[i]->ground_velocity * .65f;
                S_vector v2 = t;
                S_vector v1 = t;
                v1 += v_particle[part].velocity;
                v2 *= .001f;
                v2 += v_particle[part].velocity_end;
                v_particle[part].emitor->SetParam(PP_VELOCITY_X, FloatBits(v1.x));
                v_particle[part].emitor->SetParam(PP_VELOCITY_Y, FloatBits(v1.y));
                v_particle[part].emitor->SetParam(PP_VELOCITY_Z, FloatBits(v1.z));
                v_particle[part].emitor->SetParam(PP_VELOCITY_END_X, FloatBits(v2.x));
                v_particle[part].emitor->SetParam(PP_VELOCITY_END_Y, FloatBits(v2.y));
                v_particle[part].emitor->SetParam(PP_VELOCITY_END_Z, FloatBits(v2.z));
                v_particle[part].emitor->SetPos(wheels[i]->contact_pos);
                scene->SetFrameSector(v_particle[part].emitor);
                v_particle[part].emitor->Update();
                v_particle[part].emitor->Tick((int)wheels[i]->particle_timer);
                wheels[i]->particle_timer = 0.0f;
                v_particle[part].emitor->SetParam(PP_COLOR, (uint)color);
                v_particle[part].emitor->SetParam(PP_COLOR_END, (uint)color_end);
            }
        }
    }
}

// The exhaust's smoke: the emitter of the particle table's entry exhaust_particle is put at each exhaust pipe in
// turn, with the velocity of the pipe's point and the direction it points in, once its emit time has passed.
// FUNCTION: GAME 0x4dee90
void C_Vehicle::UpdateExhaustParticles(uint time)
{
    if ((detail_flags & VEHDETAIL_PARTICLES) && engine_on && speed < max_speed && exhaust_particle > 0 &&
        exhaust_particle < v_particle.size() && v_particle[exhaust_particle].emitor)
    {
        exhaust_timer += time;
        if (exhaust_timer >= v_particle[exhaust_particle].emitor->GetParam(PP_EMIT_TIME))
        {
            scene->SetFrameSector(v_particle[exhaust_particle].emitor);
            S_matrix m = model_matrix;
            m(3).x = m(3).y = m(3).z = 0.0f;
            for (int j = exhausts.size(); j--;)
            {
                S_vector *color = (S_vector *)v_particle[exhaust_particle].emitor->GetParam(PP_COLOR);
                S_vector *color_end = (S_vector *)v_particle[exhaust_particle].emitor->GetParam(PP_COLOR_END);
                S_vector c = *color * lightness;
                v_particle[exhaust_particle].emitor->SetParam(PP_COLOR, (uint)&c);
                c = *color_end * lightness;
                v_particle[exhaust_particle].emitor->SetParam(PP_COLOR_END, (uint)&c);
                v_particle[exhaust_particle].emitor->SetParam(PP_MAX_PARTICLES,
                    exhaust_timer / v_particle[exhaust_particle].emitor->GetParam(PP_EMIT_TIME));
                S_vector r1 = exhausts[j].dir * m;
                r1 *= exhaust_speed_min + (exhaust_speed_max - exhaust_speed_min) * (rotations / max_rotations);
                r1 *= -1.0f;
                S_vector pos = exhausts[j].pos * model_matrix;
                S_vector d = pos - world_pos;
                S_vector v = velocity - angular_velocity.Cross(d);
                S_vector t = v + r1;
                S_vector v2 = t;
                S_vector v1 = t;
                v1 += v_particle[exhaust_particle].velocity;
                v2 *= .1f;
                v2 += v_particle[exhaust_particle].velocity_end;
                v_particle[exhaust_particle].emitor->SetParam(PP_VELOCITY_X, FloatBits(v1.x));
                v_particle[exhaust_particle].emitor->SetParam(PP_VELOCITY_Y, FloatBits(v1.y));
                v_particle[exhaust_particle].emitor->SetParam(PP_VELOCITY_Z, FloatBits(v1.z));
                v_particle[exhaust_particle].emitor->SetParam(PP_VELOCITY_END_X, FloatBits(v2.x));
                v_particle[exhaust_particle].emitor->SetParam(PP_VELOCITY_END_Y, FloatBits(v2.y));
                v_particle[exhaust_particle].emitor->SetParam(PP_VELOCITY_END_Z, FloatBits(v2.z));
                v_particle[exhaust_particle].emitor->SetPos(pos);
                v_particle[exhaust_particle].emitor->Update();
                v_particle[exhaust_particle].emitor->Tick(exhaust_timer);
                v_particle[exhaust_particle].emitor->SetParam(PP_COLOR, (uint)color);
                v_particle[exhaust_particle].emitor->SetParam(PP_COLOR_END, (uint)color_end);
            }
            exhaust_timer = 0;
        }
    }
}

// A body part's dust or sparks (the PC's PS2 name takes no parameters): the emitter of the material's third particle
// entry (its absolute value, 0 for none) is put at pos with the velocity of that point, once the time passed in has
// reached its emit time. True where it ran.
// FUNCTION: GAME 0x4df510
bool C_Vehicle::UpdateBodyParticles(uint time, const S_vector *pos, int material)
{
    if (!(detail_flags & VEHDETAIL_PARTICLES))
        return false;
    int part = abs(v_materials[s_material_conv_tbl[material]].body_particle);
    if (!part)
        return false;
    if (!(v_particle.size() > part && v_particle[part].emitor))
        return false;
    if (time < v_particle[part].emitor->GetParam(PP_EMIT_TIME))
        return false;
    S_vector *color = (S_vector *)v_particle[part].emitor->GetParam(PP_COLOR);
    S_vector *color_end = (S_vector *)v_particle[part].emitor->GetParam(PP_COLOR_END);
    S_vector c = *color * lightness;
    v_particle[part].emitor->SetParam(PP_COLOR, (uint)&c);
    c = *color_end * lightness;
    v_particle[part].emitor->SetParam(PP_COLOR_END, (uint)&c);
    v_particle[part].emitor->SetParam(PP_MAX_PARTICLES, time / v_particle[part].emitor->GetParam(PP_EMIT_TIME));
    S_vector v;
    S_vector d = *pos - world_pos;
    v = velocity - angular_velocity.Cross(d);
    S_vector v2 = v;
    S_vector v1 = v;
    v1 += v_particle[part].velocity;
    v2 *= .01f;
    v2 += v_particle[part].velocity_end;
    v_particle[part].emitor->SetParam(PP_VELOCITY_X, FloatBits(v1.x));
    v_particle[part].emitor->SetParam(PP_VELOCITY_Y, FloatBits(v1.y));
    v_particle[part].emitor->SetParam(PP_VELOCITY_Z, FloatBits(v1.z));
    v_particle[part].emitor->SetParam(PP_VELOCITY_END_X, FloatBits(v2.x));
    v_particle[part].emitor->SetParam(PP_VELOCITY_END_Y, FloatBits(v2.y));
    v_particle[part].emitor->SetParam(PP_VELOCITY_END_Z, FloatBits(v2.z));
    v_particle[part].emitor->SetPos(*pos);
    scene->SetFrameSector(v_particle[part].emitor);
    v_particle[part].emitor->Update();
    v_particle[part].emitor->Tick(time);
    v_particle[part].emitor->SetParam(PP_COLOR, (uint)color);
    v_particle[part].emitor->SetParam(PP_COLOR_END, (uint)color_end);
    return true;
}

// The file's initializers by their compiler names, which reccmp pairs only by name: the original's
// .CRT$XCU entries and what they call, in the table's order (tools/enames.py keeps the names current)
// SYNTHETIC: GAME 0x4df970
// $E39

// SYNTHETIC: GAME 0x4df990
// $E38
