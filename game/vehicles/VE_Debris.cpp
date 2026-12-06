// The debris and the flashes of explosions (PS2 VE_Debris.cpp; the PC's file is the one at 0x564890-0x56615c,
// docs/game-files.md), in PS2's order: Init, Done, the tick, the debris and the flashes made, and a piece's object;
// the debris' erase last (annotated by name in VE_Debris.h).

#include "vehicles/VE_Debris.h"

#include "actors/C_actor.h"
#include "g_lines.h"
#include "mission/Mission.h"

#include "I3D/I3D.h"

// The gravity goes through a temporary, as PS2's
// FUNCTION: GAME 0x564890
bool C_Debris::Init(float gravity)
{
    this->gravity = S_vector(0.0f, -gravity, 0.0f);
    debris.clear();
    flashes.clear();
    return true;
}

// FUNCTION: GAME 0x564920
bool C_Debris::Done()
{
    for (int i = debris.size(); i--;)
    {
        debris[i].frame->LinkTo(NULL, 0);
        debris[i].frame->Release();
    }
    debris.clear();
    flashes.clear();
    return true;
}

// The debris and the flashes by the time passed, clamped to 1-83 ms: a piece of debris falls under the gravity, turns
// by its roll and goes out once it falls faster than 20 m/s, when it is unlinked, released and replaced by the last
// one; a flash is a line whose head flies off at once and whose tail follows after 0.05 s, both drifting, drawn
// through AddLine (PC only) until its time is up. The two removals erase the last element, the debris' out of line
// (0x5660e0), the flashes' inlined.
// FUNCTION: GAME 0x5649d0
void C_Debris::Tick(uint time)
{
    if (time < 1)
        time = 1;
    else if (time > 83)
        time = 83;
    float t = time * .001f;
    int i;
    for (i = debris.size(); i--;)
    {
        S_DEBRIS &d = debris[i];
        S_vector pos = d.frame->GetPos();
        d.velocity += gravity * t;
        pos += d.velocity * t;
        d.frame->SetPos(pos);
        d.roll += d.roll_speed * t;
        d.frame->SetDir(d.frame->GetDir(), d.roll);
        if (d.roll > 6.2831855f)
            d.roll -= 6.2831855f;
        if (d.roll < 0.0f)
            d.roll += 6.2831855f;
        d.frame->Update();
        if (d.velocity.y < -20.0f)
            d.alive = false;
    }
    for (i = debris.size(); i--;)
    {
        if (!debris[i].alive)
        {
            debris[i].frame->LinkTo(NULL, 0);
            debris[i].frame->Release();
            debris[i] = debris.back();
            debris.pop_back();
        }
    }
    for (i = flashes.size(); i--;)
    {
        S_FLASH &f = flashes[i];
        f.head_speed += gravity * t;
        f.head += f.head_speed * t;
        f.time += t;
        if (f.time >= .05f)
        {
            f.tail_speed += gravity * t;
            f.tail += f.tail_speed * t;
        }
        S_vector drift = f.drift * t;
        f.head += drift;
        f.tail += drift;
        AddLine(f.head, f.tail, 0xbfffffae, 0x9fffffae);
    }
    for (i = flashes.size(); i--;)
    {
        if (flashes[i].time > flashes[i].life_time)
        {
            flashes[i] = flashes.back();
            flashes.pop_back();
        }
    }
}

// Debris thrown at pos: num pieces, each a triangle object whose frame faces away from the camera, flung at a random
// speed (the direction from a random vector, normalized and scaled by time) and turning at a random rate that
// alternates in sign from piece to piece
// FUNCTION: GAME 0x565060
void C_Debris::GenerateDebris(const S_vector &pos, int num, float size, float speed, float time, const S_vector *dir)
{
    S_DEBRIS d;
    memset(&d, 0, sizeof(d));
    bool flip = true;
    for (int i = num; i--;)
    {
        d.frame = driver->CreateVisual(I3D_VISUAL_OBJECT);
        if (!d.frame)
            break;
        C_actor::DebustizeFrame(d.frame);
        if (!PrepareObject((I3D_object *)d.frame, size * (rand() * (0.3f / RAND_MAX) + 0.7f), dir))
            break;
        d.frame->SetPos(pos);
        d.frame->SetDir(-act_mission->scene->GetActiveCamera()->GetDir(), 0.0f);
        I3D_scene *scene = act_mission->scene;
        scene->SetFrameSector(d.frame);
        d.frame->SetOn(true);
        d.frame->Update();
        d.roll = 0.0f;
        if (flip)
        {
            d.roll_speed = (3.6f * PI);
            d.roll_speed *= rand() * (1.0f / RAND_MAX) + 0.7f;
        }
        else
        {
            d.roll_speed = -(3.6f * PI);
            d.roll_speed *= rand() * (1.0f / RAND_MAX) - 0.7f;
        }
        flip = !flip;
        float z = (rand() * (2.0f / RAND_MAX) - 1.0f) * speed;
        d.velocity = S_vector((rand() * (2.0f / RAND_MAX) - 1.0f) * speed, 1.0f, z);
        d.velocity.Normalize();
        d.velocity *= (0.3f * (rand() * (1.0f / RAND_MAX)) + 0.7f) * time;
        d.alive = true;
        debris.push_back(d);
    }
}

// A flash's direction is dir, its two directions across it (a and b) come out of its components (a third is picked
// where one equals dir or the other), and every flash starts from pos spread across both, flies off in dir spread
// across both too, at a speed within the limits (the speed's random part is an integer division, always 0, as in the
// original), the tail the same, and lives a time within the limits
// FUNCTION: GAME 0x565720
void C_Debris::GenerateFlash(S_FLASH_INIT *init)
{
    S_FLASH flash;
    memset(&flash, 0, sizeof(flash));
    S_vector d;
    d = *init->dir;
    if (fabs(d.x) < 0.001f)
        d.x = 0.0f;
    if (fabs(d.y) < 0.001f)
        d.y = 0.0f;
    if (fabs(d.z) < 0.001f)
        d.z = 0.0f;
    S_vector a = S_vector(-d.y, d.x, d.z);
    if (a.x == d.x && a.y == d.y && a.z == d.z)
        a = S_vector(-d.z, d.y, d.x);
    S_vector b = S_vector(d.x, -d.z, d.y);
    if ((b.x == d.x && b.y == d.y && b.z == d.z) || (b.x == a.x && b.y == a.y && b.z == a.z))
        b = S_vector(-d.z, d.y, d.x);
    float speed_range = init->speed_max - init->speed_min;
    float time_range = init->time_max - init->time_min;
    for (int i = init->count; i; i--)
    {
        float f;
        flash.head = *init->pos;
        f = (rand() % 200 - 100) * 0.01f;
        f *= init->pos_spread;
        flash.head += b * f;
        f = (rand() % 200 - 100) * 0.01f;
        f *= init->pos_spread;
        flash.head += a * f;
        flash.tail = *init->pos;
        flash.head_speed = d;
        f = (rand() % 200 - 100) * 0.01f;
        f *= init->dir_spread;
        flash.head_speed += b * f;
        f = (rand() % 200 - 100) * 0.01f;
        f *= init->dir_spread;
        flash.head_speed += a * f;
        flash.head_speed.Normalize();
        flash.head_speed *= (float)(rand() % 100 / 100) * speed_range + init->speed_min;
        flash.tail_speed = flash.head_speed;
        flash.drift = init->drift ? *init->drift : S_vector(0.0f, 0.0f, 0.0f);
        flash.time = 0.0f;
        flash.life_time = (rand() % 100) * time_range * 0.01f + init->time_min;
        flashes.push_back(flash);
    }
}

// A piece's object: two triangles back to back (a point up and two down, size tall), one material that takes dir as
// its colour (grey where there is none)
// FUNCTION: GAME 0x565d30
bool C_Debris::PrepareObject(I3D_object *obj, float size, const S_vector *dir)
{
    I3D_material *mat = driver->CreateMaterial();
    if (dir)
    {
        mat->SetAmbient(*dir);
        mat->SetDiffuse(*dir);
    }
    else
    {
        mat->SetAmbient(S_vector(0.1f, 0.1f, 0.1f));
        mat->SetDiffuse(S_vector(0.1f, 0.1f, 0.1f));
    }
    I3D_face_group *fg = driver->CreateFaceGroup();
    fg->SetMaterial(mat);
    mat->Release();
    I3D_triface *faces = fg->CreateFaces(2);
    if (!faces)
        return false;
    faces[0].vi[0] = 0;
    faces[0].vi[1] = 1;
    faces[0].vi[2] = 2;
    faces[1].vi[0] = 3;
    faces[1].vi[1] = 4;
    faces[1].vi[2] = 5;
    I3D_vertex *verts = new I3D_vertex[6];
    if (!verts)
        return false;
    memset(verts, 0, 4);
    verts[0].pos = S_vector(0.0f, 1.0f, 0.0f) * size;
    verts[0].normal = S_vector(0.0f, 0.0f, -1.0f);
    verts[1].pos = S_vector(-0.707f, -0.707f, 0.0f) * size;
    verts[1].normal = S_vector(0.0f, 0.0f, -1.0f);
    verts[2].pos = S_vector(0.707f, -0.707f, 0.0f) * size;
    verts[2].normal = S_vector(0.0f, 0.0f, -1.0f);
    verts[3].pos = S_vector(0.0f, 1.0f, 0.0f) * size;
    verts[3].normal = S_vector(0.0f, 0.0f, 1.0f);
    verts[4].pos = S_vector(0.707f, -0.707f, 0.0f) * size;
    verts[4].normal = S_vector(0.0f, 0.0f, 1.0f);
    verts[5].pos = S_vector(-0.707f, -0.707f, 0.0f) * size;
    verts[5].normal = S_vector(0.0f, 0.0f, 1.0f);
    I3D_mesh_level *level = driver->CreateMeshLevel();
    if (!level)
    {
        delete[] verts;
        return false;
    }
    level->SetVertexMesh(verts, 6);
    delete[] verts;
    level->AddFGroup(fg, false);
    level->UpdateBBox();
    I3D_mesh_object *mesh = driver->CreateMesh();
    if (!mesh)
        return false;
    mesh->SetLOD(level, 0);
    level->Release();
    mesh->UpdateBoundVolume();
    obj->SetMesh(mesh, false);
    mesh->Release();
    obj->UpdateVertices(0);
    return true;
}

// The file's initializers by their compiler names, which reccmp pairs only by name: the original's
// .CRT$XCU entries and what they call, in the table's order (tools/enames.py keeps the names current)
// SYNTHETIC: GAME 0x566130
// $E24

// SYNTHETIC: GAME 0x566150
// $E23
