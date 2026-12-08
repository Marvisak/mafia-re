// The vehicles' effects (PS2 C_Vehicle_effects.cpp; the PC's file is most likely the one at 0x4d34b0-0x4df99c,
// docs/game-files.md, whose functions are at PS2's places from Slaif to UpdateBodyParticles): the skid marks, the
// deformation and the damage, the axles, the doors, the windows, the lights, the strips, the wheels' turning and the
// particles. Nothing written yet.

#include "vehicles/C_Vehicle.h"

#include <string.h>

#include "IGraph/IGraph.h"

#include <stdlib.h>

// A float's bits for the emitters' parameters, which take them in a dword (the name is ours). Through a union's member:
// I3DFloatAsInt's address-taken local gets a slot for each call in these big frames, where the original's calls share
// one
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

// A wheel's skid marks (PS2 name): extends the mark being laid, and starts the next of the wheel's slaifs once it is
// 0.3 long
// FUNCTION: GAME 0x4d34b0
void C_Vehicle::Slaif(int wheel)
{
    S_wheel *w = wheels[wheel];
    if (!(w->flags & WHEELF_COLLISION) || !v_materials[s_material_conv_tbl[w->material]].unknown_2d ||
        !w->unknown_124 || (w->unknown_124->flags & COLLHF_UNKNOWN_10000))
    {
        SlaifEnd(wheel);
        return;
    }
    if (w->slaifs.size() <= w->unknown_16c)
        return;
    uint cur = w->unknown_16c;
    S_vector side;
    S_vector wv;
    int prev_i = cur - 1;
    if (prev_i < 0)
        prev_i = w->slaifs.size() - 1;
    if (!w->slaifs[cur].unknown_10)
        w->slaifs[cur].model_1->SetOn(true);
    if (w->slaifs[cur].unknown_10)
    {
        S_vector prev = w->unknown_160;
        S_vector dir;
        dir = w->unknown_40 * 0.05f + w->unknown_28 - prev;
        float dist = dir.Magnitude();
        if (dist < 0.05f)
            return;
        if (dist > 5.0f)
        {
            SlaifEnd(wheel);
            return;
        }
        dir.Normalize();
        S_vector heading = w->unknown_4c;
        if (heading.Dot(w->unknown_154) < 0.0f)
        {
            SlaifEnd(wheel);
            Slaif(wheel);
            return;
        }
        if (!w->slaifs[cur].unknown_11)
        {
            side = dir.Cross(w->unknown_40);
            S_vector a;
            a = w->unknown_13c - w->unknown_148;
            float len = a.Magnitude();
            a.Normalize();
            float half;
            float h;
            if (a.Dot(dir) < 0.0f)
            {
                prev = side * (w->width * 0.5f) + w->unknown_148;
                a += side;
                wv = w->unknown_13c - (side * w->width + w->unknown_148);
                half = wv.Magnitude() * 0.5f;
                h = (float)sqrt(len * len - half * half);
                S_SLAIF *s = &w->slaifs[prev_i];
                if (!s->unknown_12)
                {
                    s->model_2->SetOn(true);
                    w->slaifs[prev_i].unknown_12 = true;
                }
                w->slaifs[prev_i].model_2->SetPos(w->unknown_148);
            }
            else
            {
                prev = w->unknown_13c - side * (w->width * 0.5f);
                a += side;
                a = -a;
                wv = w->unknown_148 - (w->unknown_13c - side * w->width);
                half = wv.Magnitude() * 0.5f;
                h = (float)sqrt(len * len - half * half);
                S_SLAIF *s = &w->slaifs[prev_i];
                if (!s->unknown_12)
                {
                    s->model_2->SetOn(true);
                    w->slaifs[prev_i].unknown_12 = true;
                }
                w->slaifs[prev_i].model_2->SetPos(w->unknown_13c);
            }
            w->slaifs[prev_i].model_2->SetDir1(a, w->unknown_40);
            w->slaifs[prev_i].visual_2->SetScale(S_vector(half * 2.0f, 1.0f, h));
            w->slaifs[prev_i].model_2->Update();
            dir = w->unknown_40 * 0.05f + w->unknown_28 - prev;
            dist = dir.Magnitude();
            dir.Normalize();
        }
        if (dist <= 0.3f)
        {
            w->slaifs[cur].model_1->SetPos(prev);
            w->slaifs[cur].model_1->SetDir1(dir, w->unknown_40);
            w->slaifs[cur].visual_1->SetScale(S_vector(w->width, 1.0f, dist));
            w->slaifs[cur].model_1->Update();
            return;
        }
        w->unknown_13c = dir.Cross(w->unknown_40);
        w->unknown_13c.Normalize();
        w->unknown_13c *= w->width * 0.5f;
        w->unknown_148 = -w->unknown_13c;
        w->slaifs[cur].model_1->SetPos(prev);
        w->slaifs[cur].model_1->SetDir1(dir, w->unknown_40);
        w->slaifs[cur].visual_1->SetScale(S_vector(w->width, 1.0f, 0.3f));
        w->slaifs[cur].model_1->Update();
        w->slaifs[cur].unknown_10 = false;
        w->slaifs[cur].unknown_11 = false;
        uint next = cur + 1;
        if (!(next < w->slaifs.size()))
            next = 0;
        w->unknown_16c = next;
        dir *= 0.3f;
        prev += dir;
        w->unknown_13c += prev;
        w->unknown_148 += prev;
        w->unknown_160 = prev;
        w->slaifs[next].model_1->SetPos(prev);
        w->slaifs[next].visual_1->SetScale(S_vector(w->width, 1.0f, 0.01f));
        w->slaifs[next].model_1->Update();
        if (!w->slaifs[next].unknown_10)
            w->slaifs[next].model_1->SetOn(true);
        w->slaifs[next].unknown_10 = true;
        w->slaifs[next].unknown_11 = false;
        w->unknown_154 = w->unknown_4c;
        w->unknown_154.Normalize();
        Slaif(wheel);
    }
    else
    {
        w->slaifs[cur].unknown_10 = true;
        w->unknown_160 = w->unknown_40 * 0.05f + w->unknown_28;
        w->slaifs[cur].model_1->SetPos(w->unknown_160);
        w->slaifs[cur].visual_1->SetScale(S_vector(w->width, 1.0f, 0.01f));
        w->slaifs[cur].model_1->Update();
        w->slaifs[cur].unknown_11 = true;
        w->unknown_154 = w->unknown_4c;
        w->unknown_154.Normalize();
    }
}

// Ends a wheel's skid mark: the next pair of its marks is the next to be drawn (PS2 name)
// FUNCTION: GAME 0x4d4c90
void C_Vehicle::SlaifEnd(int wheel)
{
    S_wheel *w = wheels[wheel];
    if (w->slaifs.size() > w->unknown_16c)
    {
        if (w->slaifs[w->unknown_16c].unknown_10)
        {
            w->slaifs[w->unknown_16c].unknown_10 = false;
            w->unknown_16c++;
            if (w->unknown_16c >= w->slaifs.size())
                w->unknown_16c = 0;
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
        S_DEFORM_ZONE zone = deform_zones[i];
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
            zone.unknown_8 = fgroup->material;
            zone.unknown_8->AddRef();
            deform_zones[i].unknown_8 = driver->CreateMaterial();
            deform_zones[i].unknown_8->Duplicate(fgroup->material);
        }
        deform_zones_orig.push_back(zone);
    }
    return true;
}

// The windows' cracked texture (PS2 name)
// FUNCTION: GAME 0x4d5150
bool C_Vehicle::InitDeformGlassTexture(const char *a, const char *b)
{
    if (a && b)
    {
        for (uint i = 0; i < deform_zones.size(); i++)
        {
            if (deform_zones[i].type == DEFZONE_GLASS)
            {
                ITexture *texture;
                if (!igraph->CreateITexture("2ft19r.bmp", "2ft19r+.bmp", 4, &texture))
                {
                    deform_zones[i].unknown_8->SetTexture(texture);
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
                if (deform_zones_orig[i].mesh->num_lods > 1)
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
                    fgroup->SetMaterial(deform_zones_orig[i].unknown_8);
                    deform_zones[i].frame->SetOn(true);
                }
                deform_zones[i].mesh->GetLOD(0)->UpdateBBox();
                if (deform_zones_orig[i].mesh->num_lods > 1)
                    deform_zones[i].mesh->GetLOD(1)->UpdateBBox();
                deform_zones[i].mesh->UpdateBoundVolume();
                ((I3D_object *)deform_zones[i].frame)->UpdateVertices(0);
                if (deform_zones_orig[i].mesh->num_lods > 1)
                    ((I3D_object *)deform_zones[i].frame)->UpdateVertices(0);
                deform_zones[i].frame->SetOn(true);
                deform_zones[i].frame->Update();
                deform_zones[i].flags = 0;
            }
            deform_zones[i].unknown_20 = deform_zones[i].unknown_18;
        }
    }
    if (callback_VR)
        callback_VR(callback_context);
}

// The vehicle repaired, in the state InitDeform leaves it (PS2 name)
// FUNCTION: GAME 0x4d54e0
void C_Vehicle::InitDamage()
{
    unknown_1b4 = unknown_1b8;
    unknown_1ec = unknown_1f0;
    unknown_1b0 = 1.0f;
    for (int i = 0; i < num_wheels; i++)
    {
        wheels[i]->unknown_188 = 0;
        wheels[i]->unknown_18c = wheels[i]->unknown_190;
    }
    for (int j = lamps.size(); j--;)
    {
        lamps[j].health = unknown_cc;
        lamps[j].flags &= ~1;
    }
    for (int k = light_projectors.size(); k--;)
    {
        light_projectors[k].flags = 3;
        light_projectors[k].projector->SetTexture(light_projectors[k].texture_1);
        light_projectors[k].light->SetDiffusePower(2.0f);
    }
}

// A hit on the vehicle at pos, from dir: the lights, the deform zones and the wheels within f1 metres of it take the
// force f2 (PS2 name)
// FUNCTION: GAME 0x4d5610
void C_Vehicle::Deform(const S_vector &pos, const S_vector &dir, float f1, float f2, uint flags, const S_vector *p)
{
    int i;
    uint j;
    S_vector lpos;
    uint no_damage = flags & DEFORMF_NO_DAMAGE;
    float amount;
    if (!no_damage)
    {
        if ((flags & DEFORMF_FORCE) || unknown_c8 < f2)
        {
            float light_damage = (f2 - (unknown_d4 * 0.01f) * f2) / unknown_c4 * unknown_cc;
            for (i = lamps.size(); i--;)
            {
                if (lamps[i].flags & LIGHTF_BROKEN)
                    continue;
                if (!(lamps[i].deform_zone & LIGHT_NO_DEFORM_ZONE) &&
                    deform_zones[lamps[i].deform_zone].type == DEFZONE_LIGHT)
                    continue;
                I3D_frame *frm = lamps[i].frame;
                if ((frm->GetWorldPos() - pos).Square() < f1 * f1)
                {
                    lamps[i].health -= light_damage;
                    if (lamps[i].health < unknown_d0)
                        lamps[i].flags |= LIGHTF_BROKEN;
                    if (lamps[i].health < 0.0f)
                        lamps[i].health = 0.0f;
                    if (lamps[i].flags & LIGHTF_SPECIAL_PROJECTOR)
                    {
                        if (lamps[i].frame->GetPos().x < 0.0f)
                            SwitchSpecialProjectorTexture(lamps[i].projector, 1);
                        else
                            SwitchSpecialProjectorTexture(lamps[i].projector, 2);
                    }
                }
            }
        }
    }
    float radius_2 = f1 * f1;
    for (i = deform_zones.size(); i--;)
    {
        if (deform_zones[i].flags & DEFZONEF_HIDDEN)
            continue;
        if (!(flags & DEFORMF_FORCE) && !(deform_zones[i].unknown_14 < f2))
            continue;
        amount = f2 - (deform_zones[i].unknown_24 * 0.01f) * f2;
        float ratio = amount / deform_zones[i].unknown_10;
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
        if (fabs(ldir.x) > deform_zones[i].unknown_28)
        {
            if (ldir.x > 0.0f)
                ldir.x = deform_zones[i].unknown_28;
            else
                ldir.x = -deform_zones[i].unknown_28;
        }
        if (fabs(ldir.y) > deform_zones[i].unknown_2c)
        {
            if (ldir.y > 0.0f)
                ldir.y = deform_zones[i].unknown_2c;
            else
                ldir.y = -deform_zones[i].unknown_2c;
        }
        if (fabs(ldir.z) > deform_zones[i].unknown_30)
        {
            if (ldir.z > 0.0f)
                ldir.z = deform_zones[i].unknown_30;
            else
                ldir.z = -deform_zones[i].unknown_30;
        }
        bool deformed0 = false;
        for (j = level->num_vertices; j--;)
        {
            if ((verts[j].pos - lpos).Square() < radius_2)
            {
                deformed0 = true;
                verts[j].pos += (ldir * (((rand() % 10) * 0.1f) * 0.3f + 0.7f)) * ratio;
                S_vector delta = verts[j].pos - orig_verts[j].pos;
                if (fabs(delta.x) > deform_zones[i].unknown_28)
                {
                    if (delta.x > 0.0f)
                        delta.x = deform_zones[i].unknown_28;
                    else
                        delta.x = -deform_zones[i].unknown_28;
                }
                if (fabs(delta.y) > deform_zones[i].unknown_2c)
                {
                    if (delta.y > 0.0f)
                        delta.y = deform_zones[i].unknown_2c;
                    else
                        delta.y = -deform_zones[i].unknown_2c;
                }
                if (fabs(delta.z) > deform_zones[i].unknown_30)
                {
                    if (delta.z > 0.0f)
                        delta.z = deform_zones[i].unknown_30;
                    else
                        delta.z = -deform_zones[i].unknown_30;
                }
                verts[j].pos = orig_verts[j].pos + delta;
            }
        }
        orig_level->UnlockVertices();
        level->UnlockVertices();
        bool deformed1 = false;
        if (deform_zones_orig[i].mesh->num_lods > 1)
        {
            orig_level = deform_zones_orig[i].mesh->GetLOD(1);
            level = deform_zones[i].mesh->GetLOD(1);
            if (orig_level && level)
            {
                orig_verts = orig_level->LockVertices(0);
                verts = level->LockVertices(0);
                for (j = level->num_vertices; j--;)
                {
                    if ((verts[j].pos - lpos).Square() < radius_2)
                    {
                        deformed1 = true;
                        verts[j].pos += (ldir * (((rand() % 10) * 0.1f) * 0.3f + 0.7f)) * ratio;
                        S_vector delta = verts[j].pos - orig_verts[j].pos;
                        if (fabs(delta.x) > deform_zones[i].unknown_28)
                        {
                            if (delta.x > 0.0f)
                                delta.x = deform_zones[i].unknown_28;
                            else
                                delta.x = -deform_zones[i].unknown_28;
                        }
                        if (fabs(delta.y) > deform_zones[i].unknown_2c)
                        {
                            if (delta.y > 0.0f)
                                delta.y = deform_zones[i].unknown_2c;
                            else
                                delta.y = -deform_zones[i].unknown_2c;
                        }
                        if (fabs(delta.z) > deform_zones[i].unknown_30)
                        {
                            if (delta.z > 0.0f)
                                delta.z = deform_zones[i].unknown_30;
                            else
                                delta.z = -deform_zones[i].unknown_30;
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
                callback_DVP(callback_context, deform_zones[i].frame, deform_zones[i].type, pos,
                             S_vector(f2 * dir.x, f2 * dir.y, f2 * dir.z), false);
                continue;
            }
        }
        else if (!deformed0 && !deformed1)
            continue;
        if (callback_DVP)
            callback_DVP(callback_context, deform_zones[i].frame, deform_zones[i].type, pos,
                         S_vector(f2 * dir.x, f2 * dir.y, f2 * dir.z), true);
        if (deform_zones[i].type == DEFZONE_BUMPER)
            f2 = amount;
        unknown_f8 |= VEHDAMAGEF_UNKNOWN_1;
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
            deform_zones[i].unknown_20 -= (amount / deform_zones[i].unknown_10) * deform_zones[i].unknown_18;
            if (deform_zones[i].unknown_20 < 0.0f)
                deform_zones[i].unknown_20 = 0.0f;
        }
        deform_zones[i].flags |= DEFZONEF_DAMAGED;
        unknown_f8 |= VEHDAMAGEF_UNKNOWN_2;
        if (deform_zones[i].type == DEFZONE_GLASS)
            DeformGlass(i, dir);
        if (deform_zones[i].unknown_20 <= 0.0f)
        {
            I3D_frame *frm = deform_zones[i].frame;
            S_vector rel = frm->GetWorldPos() - world_pos;
            S_vector vel = velocity - angular_velocity.Cross(rel);
            callback_PD(callback_context, i, vel, p);
            for (j = lamps.size(); j--;)
            {
                if (lamps[j].frame == deform_zones[i].frame)
                {
                    lamps[j].health = 0;
                    lamps[j].flags |= LIGHTF_BROKEN;
                    if (lamps[j].flags & LIGHTF_SPECIAL_PROJECTOR)
                    {
                        if (lamps[j].frame->GetPos().x < 0.0f)
                            SwitchSpecialProjectorTexture(lamps[j].projector, 1);
                        else
                            SwitchSpecialProjectorTexture(lamps[j].projector, 2);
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
                    lamps[j].health = deform_zones[i].unknown_20;
                    if (lamps[j].health < unknown_d0)
                    {
                        lamps[j].flags |= LIGHTF_BROKEN;
                        if (lamps[j].flags & LIGHTF_SPECIAL_PROJECTOR)
                        {
                            if (lamps[j].frame->GetPos().x < 0.0f)
                                SwitchSpecialProjectorTexture(lamps[j].projector, 1);
                            else
                                SwitchSpecialProjectorTexture(lamps[j].projector, 2);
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
            if (!(f2 > wheel->unknown_19c))
                continue;
            if ((wheel->pos - lpos).Magnitude() < 1.0f)
            {
                unknown_f8 |= VEHDAMAGEF_UNKNOWN_2;
                if (!(wheel->flags & WHEELF_UNKNOWN_10000000))
                {
                    wheel->flags |= WHEELF_UNKNOWN_10000000;
                    wheel->unknown_18c -= (f2 - (wheel->unknown_194 * 0.01f) * f2) / wheel->unknown_198 *
                        wheel->unknown_190;
                    if (wheel->unknown_18c < 0.0f)
                    {
                        wheel->unknown_18c = 0;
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
        if (light_projectors[i].flags & 1)
            light_projectors[i].projector->SetTexture(light_projectors[i].texture_3);
        else if (light_projectors[i].flags & 2)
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
    if (deform_zones[zone].unknown_20 < deform_zones[zone].unknown_1c)
    {
        I3D_face_group *fgroup = deform_zones[zone].mesh->GetLOD(0)->GetFGroup(0);
        fgroup->SetMaterial(deform_zones[zone].unknown_8);
    }
    if (deform_zones[zone].unknown_20 <= 0.0f)
    {
        deform_zones[zone].flags |= DEFZONEF_HIDDEN;
        const char *name = NULL;
        const char *s = inside_sounds ? init.unknown_904[9] : init.unknown_db4[9];
        if (strlen(s))
            name = s;
        callback_BG(callback_context, zone, dir, name);
    }
}

// A hit's damage to the body and to the engine (PS2 name)
// FUNCTION: GAME 0x4d6720
void C_Vehicle::DamageVehicle(float damage)
{
    if (damage > unknown_1c4 && !(unknown_f8 & VEHDAMAGEF_UNKNOWN_4))
    {
        unknown_1b4 -= (damage - (unknown_1bc * 0.01f) * damage) / unknown_1c0 * unknown_1b8;
        if (unknown_1b4 < 0.0f)
            unknown_1b4 = 0.0f;
        unknown_f8 |= VEHDAMAGEF_UNKNOWN_4;
        unknown_1b0 = (unknown_1b4 / unknown_1b8) * (1.0f - unknown_1ac) + unknown_1ac;
    }
    if (unknown_1b4 <= 0.0f)
        unknown_5f0 = true;
    if (damage > unknown_1fc && !(unknown_f8 & VEHDAMAGEF_UNKNOWN_8))
    {
        unknown_1ec -= (damage - (unknown_1f4 * 0.01f) * damage) / unknown_1f8 * unknown_1f0;
        if (unknown_1ec < 0.0f)
            unknown_1ec = 0.0f;
        unknown_f8 |= VEHDAMAGEF_UNKNOWN_8;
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
            side_axles[i].frame->SetScale(S_vector(1.0f, 1.0f, d.Magnitude()));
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
            S_vector b = middle_axles[i].pos + wheels[w]->frame->GetPos() * wheels[w]->parent->GetLocalMatrix();
            S_vector d = wheels[w]->parent->GetPos() - wheels[w + 1]->parent->GetPos();
            middle_axles[i].frame->SetPos(a);
            middle_axles[i].frame->SetScale(S_vector(1.0f, 1.0f, (b - a).Magnitude()));
            d.Normalize();
            middle_axles[i].frame->SetDir(d, 0.0f);
            if (middle_axles[i].single)
            {
                S_vector up = d.Cross(S_vector(0.0f, 0.0f, 1.0f));
                wheels[w]->parent->SetDir1(wheels[w]->parent->GetDir(), up);
                up = d.Cross(S_vector(0.0f, 0.0f, -1.0f));
                wheels[w + 1]->parent->SetDir1(wheels[w + 1]->parent->GetDir(), up);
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
                if (door->angle < 0.0001f)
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
            float step = time * door->unknown_50;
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
                        door->window_pos_2.x = door->window_pos.x - (1.0f - f) * 0.1f;
                    else
                        door->window_pos_2.x = door->window_pos.x + (1.0f - f) * 0.1f;
                }
            }
            else
            {
                door->window_pos_2.y += step;
                door->window->SetOn(true);
                float f = (door->window_pos_2.y - door->window_pos_2.z) * 2.0f;
                if (door->window_pos.x <= 0.0f)
                    door->window_pos_2.x = door->window_pos.x - (1.0f - f) * 0.1f;
                else
                    door->window_pos_2.x = door->window_pos.x + (1.0f - f) * 0.1f;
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
                flash_timer = 0;
                if (lights & VLIGHT_FLASH)
                    lights &= ~VLIGHT_FLASH;
                else
                    lights |= VLIGHT_FLASH;
            }
            if (lights & VLIGHT_FLASH)
            {
                lights &= ~VLIGHT_UNKNOWN_20;
                lights |= VLIGHT_UNKNOWN_10;
            }
            else
            {
                lights &= ~VLIGHT_UNKNOWN_10;
                lights |= VLIGHT_UNKNOWN_20;
            }
        }
        else if (old_lights & VLIGHT_LIGHT)
            lights &= ~(VLIGHT_UNKNOWN_10 | VLIGHT_UNKNOWN_20);
        blink_timer += time;
        if (lights & VLIGHT_BLINK)
        {
            if (blink_timer >= blink_on_time)
            {
                blink_timer = 0;
                lights &= ~VLIGHT_BLINK;
            }
        }
        else if (blink_timer >= blink_off_time)
        {
            blink_timer = 0;
            lights |= VLIGHT_BLINK;
        }
        if (lights & VLIGHT_UNKNOWN_8000)
        {
            if (gear < 0)
                lights |= VLIGHT_UNKNOWN_1000;
            else
                lights &= ~VLIGHT_UNKNOWN_1000;
        }
        if (lights & VLIGHT_UNKNOWN_800)
        {
            if (brake_value > 0.0f)
                lights |= VLIGHT_UNKNOWN_100;
            else
                lights &= ~VLIGHT_UNKNOWN_100;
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
                                if (lamps[i].projector->GetParent() != unknown_ac)
                                    lamps[i].projector->LinkTo(unknown_ac, 0);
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
                                if (lamps[i].projector_light->GetParent() != unknown_ac)
                                    lamps[i].projector_light->LinkTo(unknown_ac, 0);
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
                                if (lamps[i].projector->GetParent() != unknown_ac)
                                    lamps[i].projector->LinkTo(unknown_ac, 0);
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
                                if (lamps[i].projector_light->GetParent() != unknown_ac)
                                    lamps[i].projector_light->LinkTo(unknown_ac, 0);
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
                        if (lights & VLIGHT_PROJECTOR_UNKNOWN_400000)
                        {
                            if (lamps[i].projector)
                            {
                                if (detail_flags & VEHDETAIL_PROJECTORS)
                                {
                                    if (lamps[i].projector->GetParent() != unknown_ac)
                                        lamps[i].projector->LinkTo(unknown_ac, 0);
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
                                    if (lamps[i].projector_light->GetParent() != unknown_ac)
                                        lamps[i].projector_light->LinkTo(unknown_ac, 0);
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
                else if ((lights & VLIGHT_UNKNOWN_100) && !(lamps[i].flags & LIGHTF_BROKEN) &&
                         (detail_flags & VEHDETAIL_LIGHTS))
                {
                    if (lamps[i].billboard)
                        lamps[i].billboard->SetOn(true);
                    if (lights & VLIGHT_PROJECTOR_UNKNOWN_400000)
                    {
                        if (lamps[i].projector)
                        {
                            if (detail_flags & VEHDETAIL_PROJECTORS)
                            {
                                if (lamps[i].projector->GetParent() != unknown_ac)
                                    lamps[i].projector->LinkTo(unknown_ac, 0);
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
                                if (lamps[i].projector_light->GetParent() != unknown_ac)
                                    lamps[i].projector_light->LinkTo(unknown_ac, 0);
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
                        if (lights & VLIGHT_PROJECTOR_UNKNOWN_400000)
                        {
                            if (lamps[i].projector)
                            {
                                if (detail_flags & VEHDETAIL_PROJECTORS)
                                {
                                    if (lamps[i].projector->GetParent() != unknown_ac)
                                        lamps[i].projector->LinkTo(unknown_ac, 0);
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
                                    if (lamps[i].projector_light->GetParent() != unknown_ac)
                                        lamps[i].projector_light->LinkTo(unknown_ac, 0);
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
                else if ((lights & VLIGHT_UNKNOWN_100) && !(lamps[i].flags & LIGHTF_BROKEN) &&
                         (detail_flags & VEHDETAIL_LIGHTS))
                {
                    if (lamps[i].billboard)
                        lamps[i].billboard->SetOn(true);
                    if (lights & VLIGHT_PROJECTOR_UNKNOWN_400000)
                    {
                        if (lamps[i].projector)
                        {
                            if (detail_flags & VEHDETAIL_PROJECTORS)
                            {
                                if (lamps[i].projector->GetParent() != unknown_ac)
                                    lamps[i].projector->LinkTo(unknown_ac, 0);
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
                                if (lamps[i].projector_light->GetParent() != unknown_ac)
                                    lamps[i].projector_light->LinkTo(unknown_ac, 0);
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
                if ((lights & VLIGHT_UNKNOWN_10) && !(lamps[i].flags & LIGHTF_BROKEN) &&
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
                                if (lamps[i].projector->GetParent() != unknown_ac)
                                    lamps[i].projector->LinkTo(unknown_ac, 0);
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
                                if (lamps[i].projector_light->GetParent() != unknown_ac)
                                    lamps[i].projector_light->LinkTo(unknown_ac, 0);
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
                if ((lights & VLIGHT_UNKNOWN_20) && !(lamps[i].flags & LIGHTF_BROKEN) &&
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
                                if (lamps[i].projector->GetParent() != unknown_ac)
                                    lamps[i].projector->LinkTo(unknown_ac, 0);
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
                                if (lamps[i].projector_light->GetParent() != unknown_ac)
                                    lamps[i].projector_light->LinkTo(unknown_ac, 0);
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
                                if (lamps[i].projector->GetParent() != unknown_ac)
                                    lamps[i].projector->LinkTo(unknown_ac, 0);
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
                                if (lamps[i].projector_light->GetParent() != unknown_ac)
                                    lamps[i].projector_light->LinkTo(unknown_ac, 0);
                                if (lamps[i].flags & LIGHTF_SPECIAL_PROJECTOR)
                                {
                                    light_projectors[lamps[i].projector_index].flags |= LPROJF_PLACED;
                                    lamps[i].projector_light->SetPos(
                                        light_projectors[lamps[i].projector_index].frame->GetWorldPos());
                                    lamps[i].projector_light->SetDir(unknown_c3c, 0.0f);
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
                if ((lights & VLIGHT_UNKNOWN_100) && !(lamps[i].flags & LIGHTF_BROKEN) &&
                    (detail_flags & VEHDETAIL_LIGHTS))
                {
                    if (lamps[i].billboard)
                        lamps[i].billboard->SetOn(true);
                    if (lights & VLIGHT_PROJECTOR_UNKNOWN_1000000)
                    {
                        if (lamps[i].projector)
                        {
                            if (detail_flags & VEHDETAIL_PROJECTORS)
                            {
                                if (lamps[i].projector->GetParent() != unknown_ac)
                                    lamps[i].projector->LinkTo(unknown_ac, 0);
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
                                if (lamps[i].projector_light->GetParent() != unknown_ac)
                                    lamps[i].projector_light->LinkTo(unknown_ac, 0);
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
            case LIGHTTYPE_BACK:
                if ((lights & VLIGHT_UNKNOWN_1000) && !(lamps[i].flags & LIGHTF_BROKEN) &&
                    (detail_flags & VEHDETAIL_LIGHTS))
                {
                    if (lamps[i].billboard)
                        lamps[i].billboard->SetOn(true);
                    if (lights & VLIGHT_PROJECTOR_UNKNOWN_2000000)
                    {
                        if (lamps[i].projector)
                        {
                            if (detail_flags & VEHDETAIL_PROJECTORS)
                            {
                                if (lamps[i].projector->GetParent() != unknown_ac)
                                    lamps[i].projector->LinkTo(unknown_ac, 0);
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
                                if (lamps[i].projector_light->GetParent() != unknown_ac)
                                    lamps[i].projector_light->LinkTo(unknown_ac, 0);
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

// The strips between the wheels (PS2 UpdateStrips; its strips are meshes whose vertices it moves, the PC's frames
// it stretches and turns): each strip with STRIPF_DYNAMIC stretches from the vehicle's wheel (or from the strip's own
// frame) to the next wheel; then the texture's scroll
// FUNCTION: GAME 0x4dc170
void C_Vehicle::UpdateStrips(float time)
{
    int i;
    for (i = strips_l.size(); i--;)
    {
        S_vector a;
        if (strips_l[i].kind & STRIPF_DYNAMIC)
        {
            if (strips_l[i].kind & STRIPF_FRONT)
            {
                a = strips_l[i].frame->GetPos();
                a.x = 0.0f;
                S_wheel *w = wheels[strips_l[i].number];
                float d0 = -(w->radius + w->unknown_94);
                S_vector b = S_vector(w->pos.x, d0 + w->pos.y, w->pos.z);
                b.x = 0.0f;
                strips_l[i].frame->SetScale(S_vector(1.0f, 1.0f, (a - b).Magnitude() * (1.0f / strips_l[i].length)));
                a = a - b;
                a.Normalize();
            }
            else if (strips_l[i].kind & STRIPF_BACK)
            {
                a = strips_l[i].frame->GetPos();
                a.x = 0.0f;
                S_wheel *w = wheels[strips_l[i].number];
                float d1 = -(w->radius + w->unknown_94);
                S_vector b = S_vector(w->pos.x, d1 + w->pos.y, w->pos.z);
                b.x = 0.0f;
                strips_l[i].frame->SetScale(S_vector(1.0f, 1.0f, (a - b).Magnitude() * (1.0f / strips_l[i].length)));
                a = b - a;
                a.Normalize();
            }
            else
            {
                S_wheel *w = wheels[strips_l[i].number];
                float d2 = -(w->radius + w->unknown_94);
                a = S_vector(w->pos.x, d2 + w->pos.y, w->pos.z);
                a.x = 0.0f;
                w = wheels[strips_l[i].number + 2];
                float d3 = -(w->radius + w->unknown_94);
                S_vector b = S_vector(w->pos.x, d3 + w->pos.y, w->pos.z);
                b.x = 0.0f;
                strips_l[i].frame->SetScale(S_vector(1.0f, 1.0f, (a - b).Magnitude() * (1.0f / strips_l[i].length)));
                strips_l[i].frame->SetPos(S_vector(strips_l[i].frame->GetPos().x, a.y, a.z));
                a = a - b;
                a.Normalize();
            }
            strips_l[i].frame->SetDir(a, 0.0f);
            strips_l[i].frame->Update();
        }
    }
    for (i = strips_r.size(); i--;)
    {
        S_vector a;
        if (strips_r[i].kind & STRIPF_DYNAMIC)
        {
            if (strips_r[i].kind & STRIPF_FRONT)
            {
                a = strips_r[i].frame->GetPos();
                a.x = 0.0f;
                S_wheel *w = wheels[strips_r[i].number];
                float d4 = -(w->radius + w->unknown_94);
                S_vector b = S_vector(w->pos.x, d4 + w->pos.y, w->pos.z);
                b.x = 0.0f;
                strips_r[i].frame->SetScale(S_vector(1.0f, 1.0f, (a - b).Magnitude() * (1.0f / strips_r[i].length)));
                a = a - b;
                a.Normalize();
            }
            else if (strips_r[i].kind & STRIPF_BACK)
            {
                a = strips_r[i].frame->GetPos();
                a.x = 0.0f;
                S_wheel *w = wheels[strips_r[i].number];
                float d5 = -(w->radius + w->unknown_94);
                S_vector b = S_vector(w->pos.x, d5 + w->pos.y, w->pos.z);
                b.x = 0.0f;
                strips_r[i].frame->SetScale(S_vector(1.0f, 1.0f, (a - b).Magnitude() * (1.0f / strips_r[i].length)));
                a = b - a;
                a.Normalize();
            }
            else
            {
                S_wheel *w = wheels[strips_r[i].number];
                float d6 = -(w->radius + w->unknown_94);
                a = S_vector(w->pos.x, d6 + w->pos.y, w->pos.z);
                a.x = 0.0f;
                w = wheels[strips_r[i].number + 2];
                float d7 = -(w->radius + w->unknown_94);
                S_vector b = S_vector(w->pos.x, d7 + w->pos.y, w->pos.z);
                b.x = 0.0f;
                strips_r[i].frame->SetScale(S_vector(1.0f, 1.0f, (a - b).Magnitude() * (1.0f / strips_r[i].length)));
                strips_r[i].frame->SetPos(S_vector(strips_r[i].frame->GetPos().x, a.y, a.z));
                a = a - b;
                a.Normalize();
            }
            strips_r[i].frame->SetDir(a, 0.0f);
            strips_r[i].frame->Update();
        }
    }
    if (strips_l.size())
    {
        strip_u_l = (rotations - min_rotations) / (max_rotations - min_rotations) * unknown_18 * time + strip_u_l;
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
        strip_u_r = (rotations - min_rotations) / (max_rotations - min_rotations) * unknown_18 * time + strip_u_r;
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

// The engine's smoke: the emitter of the particle table's entry unknown_1d4 (or unknown_1d8, where the table is longer)
// is lifted to the SMOKE_MOTOR dummy and given the velocity of that point; it runs once its emit time has passed. False
// where the table has the entry, whether or not it ran.
// FUNCTION: GAME 0x4dd7a0
bool C_Vehicle::UpdateMotorParticles(uint time)
{
    bool result = true;
    int index;
    if (!(detail_flags & VEHDETAIL_PARTICLES))
        return true;
    if (!(unknown_1c8 > unknown_1b4 && unknown_1d0 > speed))
        goto done;
    index = unknown_1d4;
    if (unknown_1cc > unknown_1b4 && unknown_1d8)
    {
        if (v_particle.size() > unknown_1d8)
            index = unknown_1d8;
    }
    if (!(index > 0 && v_particle.size() > index))
        goto done;
    if (v_particle[index].emitor && unknown_2e0)
    {
        unknown_1dc += time;
        if (unknown_1dc >= v_particle[index].emitor->GetParam(PP_EMIT_TIME))
        {
            S_vector *color = (S_vector *)v_particle[index].emitor->GetParam(PP_COLOR);
            S_vector *color_end = (S_vector *)v_particle[index].emitor->GetParam(PP_COLOR_END);
            S_vector c = *color * unknown_b0;
            v_particle[index].emitor->SetParam(PP_COLOR, (uint)&c);
            c = S_vector(color_end->x * unknown_b0, color_end->y * unknown_b0, color_end->z * unknown_b0);
            v_particle[index].emitor->SetParam(PP_COLOR_END, (uint)&c);
            v_particle[index].emitor->SetParam(PP_MAX_PARTICLES,
                unknown_1dc / v_particle[index].emitor->GetParam(PP_EMIT_TIME));
            S_vector pos = smoke_pos * model_matrix;
            S_vector d = pos - world_pos;
            S_vector v = velocity - angular_velocity.Cross(d);
            S_vector v2 = v;
            S_vector v1 = v;
            v1 += v_particle[index].velocity;
            v2 *= 0.1f;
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
            v_particle[index].emitor->Tick(unknown_1dc);
            unknown_1dc = 0;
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
    float k = 1.0f - speed / unknown_388;
    if (k < 0.0f)
        k = 0.0f;
    steer_max = (unknown_608 - unknown_60c) * k + unknown_60c;
    if (!analog_steer)
    {
        float step;
        if (steer_target * steer < 0.0f || fabs(steer_target) < fabs(steer))
            step = (unknown_618 - unknown_620) * k + unknown_620;
        else
            step = (unknown_614 - unknown_61c) * k + unknown_61c;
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
    unknown_634 = fabs(steer) / unknown_608 * unknown_62c;
    for (int i = num_wheels; i--;)
    {
        S_wheel *wheel = wheels[i];
        if (wheel->flags & WHEELF_UNKNOWN_1)
        {
            S_quat q;
            if (wheel->pos.z < empty_center_of_mass.z)
            {
                if (steer > 0.0f)
                {
                    if (i % 2 == 0)
                        q.Make(S_vector(0.0f, 1.0f, 0.0f), (steer - unknown_634) * wheel->unknown_11c);
                    else
                        q.Make(S_vector(0.0f, 1.0f, 0.0f), wheel->unknown_11c * steer);
                }
                else
                {
                    if (i % 2 == 0)
                        q.Make(S_vector(0.0f, 1.0f, 0.0f), wheel->unknown_11c * steer);
                    else
                        q.Make(S_vector(0.0f, 1.0f, 0.0f), (steer + unknown_634) * wheel->unknown_11c);
                }
            }
            else
            {
                if (steer > 0.0f)
                {
                    if (i % 2 == 0)
                        q.Make(S_vector(0.0f, 1.0f, 0.0f), -((steer - unknown_634) * wheel->unknown_11c));
                    else
                        q.Make(S_vector(0.0f, 1.0f, 0.0f), -(wheel->unknown_11c * steer));
                }
                else
                {
                    if (i % 2 == 0)
                        q.Make(S_vector(0.0f, 1.0f, 0.0f), -(wheel->unknown_11c * steer));
                    else
                        q.Make(S_vector(0.0f, 1.0f, 0.0f), -((steer + unknown_634) * wheel->unknown_11c));
                }
            }
            wheel->parent->SetRot(q);
        }
    }
}

// FUNCTION: GAME 0x4de020
void C_Vehicle::UpdateRotationWheels(float time)
{
    float k = 6.2831855f / gear_ratios[gear] * rotations * time;
    for (int i = num_wheels; i--;)
    {
        S_wheel *wheel = wheels[i];
        if (!(wheel->flags & WHEELF_UNKNOWN_20) && !(wheel->flags & WHEELF_DROPPED_OUT))
        {
            S_quat q;
            if (!(wheel->flags & (WHEELF_DRIVE | WHEELF_UNKNOWN_200)))
            {
                wheel->unknown_114 = wheel->unknown_114 - wheel->unknown_64.Dot(wheel->unknown_58) / wheel->radius;
                if (wheel->unknown_114 > 6.2831855f)
                    wheel->unknown_114 -= 6.2831855f;
                else if (wheel->unknown_114 < 0.0f)
                    wheel->unknown_114 += 6.2831855f;
                q.Make(S_vector(1.0f, 0.0f, 0.0f), wheel->unknown_114);
            }
            else
            {
                if (wheel->flags & WHEELF_UNKNOWN_80)
                {
                    if (gear > 0)
                        wheel->unknown_114 -= unknown_5b0 / wheel->radius * k;
                    else if (gear == -1)
                        wheel->unknown_114 += unknown_5b0 / wheel->radius * k;
                }
                else
                {
                    float dist;
                    if (wheel->flags & WHEELF_COLLISION)
                        dist = wheel->unknown_64.Dot(wheel->unknown_58);
                    else
                        dist = wheel->unknown_64.Dot(unknown_c3c);
                    wheel->unknown_114 -= dist / wheel->radius;
                }
                if (wheel->unknown_114 > 6.2831855f)
                    wheel->unknown_114 -= 6.2831855f;
                else if (wheel->unknown_114 < 0.0f)
                    wheel->unknown_114 += 6.2831855f;
                q.Make(S_vector(1.0f, 0.0f, 0.0f), wheel->unknown_114);
            }
            S_quat q2;
            q2.Make(wheel->frame->GetDir(), wheel->unknown_188);
            q *= q2;
            wheel->frame->SetRot(q);
        }
        wheel->unknown_64.Zero();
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
        int part = v_materials[s_material_conv_tbl[wheels[i]->material]].unknown_24;
        if (part && (wheels[i]->flags & (WHEELF_UNKNOWN_1000000 | WHEELF_UNKNOWN_80 | WHEELF_UNKNOWN_20)) &&
            v_particle.size() > part && v_particle[part].emitor &&
            (wheels[i]->unknown_4c.Square() > 1.0f || (wheels[i]->flags & WHEELF_UNKNOWN_80)))
        {
            emitted = true;
            wheels[i]->unknown_1cc += time;
            if (wheels[i]->unknown_1cc >= (float)v_particle[part].emitor->GetParam(PP_EMIT_TIME))
            {
                S_vector *color = (S_vector *)v_particle[part].emitor->GetParam(PP_COLOR);
                S_vector *color_end = (S_vector *)v_particle[part].emitor->GetParam(PP_COLOR_END);
                S_vector c = S_vector(color->x * unknown_b0, color->y * unknown_b0, color->z * unknown_b0);
                v_particle[part].emitor->SetParam(PP_COLOR, (uint)&c);
                c = *color_end * unknown_b0;
                v_particle[part].emitor->SetParam(PP_COLOR_END, (uint)&c);
                v_particle[part].emitor->SetParam(PP_MAX_PARTICLES,
                    (int)(wheels[i]->unknown_1cc / v_particle[part].emitor->GetParam(PP_EMIT_TIME)));
                S_vector v2 = wheels[i]->unknown_4c;
                S_vector v1 = wheels[i]->unknown_4c;
                v1 += v_particle[part].velocity;
                v2 *= 0.01f;
                v2 += v_particle[part].velocity_end;
                v_particle[part].emitor->SetParam(PP_VELOCITY_X, FloatBits(v1.x));
                v_particle[part].emitor->SetParam(PP_VELOCITY_Y, FloatBits(v1.y));
                v_particle[part].emitor->SetParam(PP_VELOCITY_Z, FloatBits(v1.z));
                v_particle[part].emitor->SetParam(PP_VELOCITY_END_X, FloatBits(v2.x));
                v_particle[part].emitor->SetParam(PP_VELOCITY_END_Y, FloatBits(v2.y));
                v_particle[part].emitor->SetParam(PP_VELOCITY_END_Z, FloatBits(v2.z));
                v_particle[part].emitor->SetPos(wheels[i]->unknown_28);
                scene->SetFrameSector(v_particle[part].emitor);
                v_particle[part].emitor->Update();
                v_particle[part].emitor->Tick((int)wheels[i]->unknown_1cc);
                wheels[i]->unknown_1cc = 0.0f;
                v_particle[part].emitor->SetParam(PP_COLOR, (uint)color);
                v_particle[part].emitor->SetParam(PP_COLOR_END, (uint)color_end);
            }
        }
        part = v_materials[s_material_conv_tbl[wheels[i]->material]].unknown_20;
        if (part && !emitted && speed > 3.0f && v_particle.size() > part && v_particle[part].emitor)
        {
            wheels[i]->unknown_1cc += time;
            if (wheels[i]->unknown_1cc >= (float)v_particle[part].emitor->GetParam(PP_EMIT_TIME))
            {
                S_vector *color = (S_vector *)v_particle[part].emitor->GetParam(PP_COLOR);
                S_vector *color_end = (S_vector *)v_particle[part].emitor->GetParam(PP_COLOR_END);
                S_vector c = S_vector(color->x * unknown_b0, color->y * unknown_b0, color->z * unknown_b0);
                v_particle[part].emitor->SetParam(PP_COLOR, (uint)&c);
                c = *color_end * unknown_b0;
                v_particle[part].emitor->SetParam(PP_COLOR_END, (uint)&c);
                v_particle[part].emitor->SetParam(PP_MAX_PARTICLES,
                    (int)(wheels[i]->unknown_1cc / v_particle[part].emitor->GetParam(PP_EMIT_TIME)));
                S_vector t = wheels[i]->unknown_4c * 0.65f;
                S_vector v2 = t;
                S_vector v1 = t;
                v1 += v_particle[part].velocity;
                v2 *= 0.001f;
                v2 += v_particle[part].velocity_end;
                v_particle[part].emitor->SetParam(PP_VELOCITY_X, FloatBits(v1.x));
                v_particle[part].emitor->SetParam(PP_VELOCITY_Y, FloatBits(v1.y));
                v_particle[part].emitor->SetParam(PP_VELOCITY_Z, FloatBits(v1.z));
                v_particle[part].emitor->SetParam(PP_VELOCITY_END_X, FloatBits(v2.x));
                v_particle[part].emitor->SetParam(PP_VELOCITY_END_Y, FloatBits(v2.y));
                v_particle[part].emitor->SetParam(PP_VELOCITY_END_Z, FloatBits(v2.z));
                v_particle[part].emitor->SetPos(wheels[i]->unknown_28);
                scene->SetFrameSector(v_particle[part].emitor);
                v_particle[part].emitor->Update();
                v_particle[part].emitor->Tick((int)wheels[i]->unknown_1cc);
                wheels[i]->unknown_1cc = 0.0f;
                v_particle[part].emitor->SetParam(PP_COLOR, (uint)color);
                v_particle[part].emitor->SetParam(PP_COLOR_END, (uint)color_end);
            }
        }
    }
}

// The exhaust's smoke: the emitter of the particle table's entry unknown_460 is put at each exhaust pipe in turn, with
// the velocity of the pipe's point and the direction it points in, once its emit time has passed.
// FUNCTION: GAME 0x4dee90
void C_Vehicle::UpdateExhaustParticles(uint time)
{
    if ((detail_flags & VEHDETAIL_PARTICLES) && engine_on && speed < max_speed && unknown_460 > 0 &&
        unknown_460 < v_particle.size() && v_particle[unknown_460].emitor)
    {
        unknown_464 += time;
        if (unknown_464 >= v_particle[unknown_460].emitor->GetParam(PP_EMIT_TIME))
        {
            scene->SetFrameSector(v_particle[unknown_460].emitor);
            S_matrix m = model_matrix;
            m(3).x = m(3).y = m(3).z = 0.0f;
            for (int j = exhausts.size(); j--;)
            {
                S_vector *color = (S_vector *)v_particle[unknown_460].emitor->GetParam(PP_COLOR);
                S_vector *color_end = (S_vector *)v_particle[unknown_460].emitor->GetParam(PP_COLOR_END);
                S_vector c = *color * unknown_b0;
                v_particle[unknown_460].emitor->SetParam(PP_COLOR, (uint)&c);
                c = *color_end * unknown_b0;
                v_particle[unknown_460].emitor->SetParam(PP_COLOR_END, (uint)&c);
                v_particle[unknown_460].emitor->SetParam(PP_MAX_PARTICLES,
                    unknown_464 / v_particle[unknown_460].emitor->GetParam(PP_EMIT_TIME));
                S_vector r1 = exhausts[j].dir * m;
                r1 *= unknown_46c + (unknown_470 - unknown_46c) * (rotations / max_rotations);
                r1 *= -1.0f;
                S_vector pos = exhausts[j].pos * model_matrix;
                S_vector d = pos - world_pos;
                S_vector v = velocity - angular_velocity.Cross(d);
                S_vector t = v + r1;
                S_vector v2 = t;
                S_vector v1 = t;
                v1 += v_particle[unknown_460].velocity;
                v2 *= 0.1f;
                v2 += v_particle[unknown_460].velocity_end;
                v_particle[unknown_460].emitor->SetParam(PP_VELOCITY_X, FloatBits(v1.x));
                v_particle[unknown_460].emitor->SetParam(PP_VELOCITY_Y, FloatBits(v1.y));
                v_particle[unknown_460].emitor->SetParam(PP_VELOCITY_Z, FloatBits(v1.z));
                v_particle[unknown_460].emitor->SetParam(PP_VELOCITY_END_X, FloatBits(v2.x));
                v_particle[unknown_460].emitor->SetParam(PP_VELOCITY_END_Y, FloatBits(v2.y));
                v_particle[unknown_460].emitor->SetParam(PP_VELOCITY_END_Z, FloatBits(v2.z));
                v_particle[unknown_460].emitor->SetPos(pos);
                v_particle[unknown_460].emitor->Update();
                v_particle[unknown_460].emitor->Tick(unknown_464);
                v_particle[unknown_460].emitor->SetParam(PP_COLOR, (uint)color);
                v_particle[unknown_460].emitor->SetParam(PP_COLOR_END, (uint)color_end);
            }
            unknown_464 = 0;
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
    int part = abs(v_materials[s_material_conv_tbl[material]].unknown_28);
    if (!part)
        return false;
    if (!(v_particle.size() > part && v_particle[part].emitor))
        return false;
    if (time < v_particle[part].emitor->GetParam(PP_EMIT_TIME))
        return false;
    S_vector *color = (S_vector *)v_particle[part].emitor->GetParam(PP_COLOR);
    S_vector *color_end = (S_vector *)v_particle[part].emitor->GetParam(PP_COLOR_END);
    S_vector c = *color * unknown_b0;
    v_particle[part].emitor->SetParam(PP_COLOR, (uint)&c);
    c = *color_end * unknown_b0;
    v_particle[part].emitor->SetParam(PP_COLOR_END, (uint)&c);
    v_particle[part].emitor->SetParam(PP_MAX_PARTICLES, time / v_particle[part].emitor->GetParam(PP_EMIT_TIME));
    S_vector v;
    S_vector d = *pos - world_pos;
    v = velocity - angular_velocity.Cross(d);
    S_vector v2 = v;
    S_vector v1 = v;
    v1 += v_particle[part].velocity;
    v2 *= 0.01f;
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
// $E29

// SYNTHETIC: GAME 0x4df990
// $E28
