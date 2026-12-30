// The objects scattered around a frame (PC only, the file's name is ours, after the class; the PC's file is the one
// at 0x58e350-0x58f15c, docs/game-files.md), which starts with the constructor: copies of the frame's first children
// that lean back and forth as things push them. Last, after the file's static vector, the vector's insert.

#include "actors/C_scatter.h"

#include "collision/g_c_glob.h"
#include "C_chunk.h"
#include "Main.h"

#include <stdlib.h>
#include <string.h>

// FUNCTION: GAME 0x58e350
C_scatter::C_scatter()
{
    type = ACTOR_SCATTER;
    radius = 1.0f;
    for (int i = 0; i < SCATTER_MODELS; i++)
        counts[i] = 0;
}

// FUNCTION: GAME 0x58e3c0
C_scatter::~C_scatter()
{
}

// Only a model can be a scatter
// FUNCTION: GAME 0x58e3f0
bool C_scatter::Init(I3D_frame *frm)
{
    if (!frm)
        return false;
    if (frm->GetType() != FRAME_MODEL)
        return false;
    return C_actor::Init(frm) ? true : false;
}

// The mission's data: the radius, then the numbers
// FUNCTION: GAME 0x58e420
bool C_scatter::SaveData(C_chunk *chunk)
{
    chunk->Write(&radius, sizeof(radius));
    chunk->Write(counts, sizeof(counts));
    return true;
}

// FUNCTION: GAME 0x58e470
bool C_scatter::LoadData(C_chunk *chunk)
{
    chunk->Read(&radius, sizeof(radius));
    chunk->Read(counts, sizeof(counts));
    return true;
}

// FUNCTION: GAME 0x58e550
void C_scatter::DuplicateFrom(C_actor *act)
{
    C_actor::DuplicateFrom(act);
    C_scatter *scatter = (C_scatter *)act;
    radius = scatter->radius;
    for (int i = 0; i < SCATTER_MODELS; i++)
        counts[i] = scatter->counts[i];
}

// The objects of each of the frame's first children that is a visual, the child itself the first, put at random within
// the radius around the frame, on the ground (a line from a metre above to a metre below), each with a random
// stiffness and a collision sphere
// FUNCTION: GAME 0x58e590
void C_scatter::GameInit()
{
    S_scatter_object obj;
    C_actor::GameInit();
    not_saved = true;
    frame->SetDir(S_vector(0.0f, 0.0f, 1.0f), 0.0f);
    frame->Update();
    memset(&obj, 0, sizeof(obj));

    I3D_visual *vis[SCATTER_MODELS];
    uint i;
    for (i = 0; i < SCATTER_MODELS; i++)
    {
        vis[i] = NULL;
        if (counts[i] && i < (uint)frame->NumChildren())
        {
            if (frame->GetChild(i)->GetType() == FRAME_VISUAL)
                vis[i] = (I3D_visual *)frame->GetChild(i);
        }
    }

    for (i = 0; i < SCATTER_MODELS; i++)
    {
        if (counts[i] == 0)
            continue;
        if (!vis[i])
            continue;

        obj.frame = vis[i];
        obj.frame->m_RefCount++;
        obj.dir = S_vector(0.0f, 0.0f, 0.0f);
        obj.last_dir = S_vector(0.0f, 0.0f, 0.0f);
        obj.force = S_vector(0.0f, 0.0f, 0.0f);
        std::vector<S_scatter_object> &instances = objects;
        std::vector<S_scatter_object>::iterator e = instances.end();
#pragma inline_depth(0)
        instances.insert(e, 1, obj);
#pragma inline_depth()

        for (uint k = 1; k < counts[i]; k++)
        {
            obj.frame = driver->CreateVisual(I3D_VISUAL_OBJECT);
            obj.frame->Duplicate(vis[i]);
            obj.frame->LinkTo(frame, 0);
            std::vector<S_scatter_object>::iterator e2 = instances.end();
#pragma inline_depth(0)
            instances.insert(e2, 1, obj);
#pragma inline_depth()
        }
    }

    for (std::vector<S_scatter_object>::iterator it = objects.begin(); it < objects.end(); it++)
    {
        S_vector pos;
        S_scatter_object *o = &*it;
        float angle = rand() * (2.0f * PI / 32767.0f);
        float radius = (float)sqrt(rand() * (1.0f / 32767.0f)) * this->radius;
        pos = S_vector((float)(sin(angle) * radius), 0.0f, (float)(cos(angle) * radius));
        pos += frame->GetWorldPos();

        gifCollision.TestLineV(S_vector(pos.x, pos.y + 1.0f, pos.z), S_vector(0.0f, -2.0f, 0.0f), &pos, NULL,
            0, 0);

        pos -= frame->GetWorldPos();
        o->frame->SetPos(pos);
        o->frame->Update();
        o->stiffness = 0.25f + rand() * (2.0f / 32767.0f);
        o->coll.type = DYNCOLL_SCATTER;
        o->coll.owner = this;
        I3D_bsphere *bs = (I3D_bsphere *)o->coll.bsphere;
        const S_vector &center = o->frame->GetWorldPos();
        memcpy(bs, &(const S_vector &)S_vector(center.x, center.y + 0.2f, center.z), sizeof(S_vector));
        bs->radius = 0.4f;
        gifCollision.DynInsert(&o->coll);
        C_actor::DebustizeFrame(o->frame);
    }
}

// The objects' collisions taken out and their frames given back
// FUNCTION: GAME 0x58e9d0
void C_scatter::GameDone()
{
    C_actor::GameDone();
    for (S_scatter_object *o = objects.begin(); o < objects.end(); o++)
    {
        gifCollision.DynErase(&o->coll);
        o->frame->Release();
    }
    objects.clear();
}

// A line test hit one of the objects (LineInDynamicsInnerDyn's): the line's direction in x and z, times 100, pushes it,
// and the force's x and z are kept to 5 at most (both scaled down by the larger one)
// FUNCTION: GAME 0x58ea30
void C_scatter::LineHit(tDynamicCollObject *obj, tCLineParam &p)
{
    S_scatter_object *o = (S_scatter_object *)obj;
    o->force += S_vector(p.dir.x, 0.0f, p.dir.z) * 100.0f;
    float m = (float)fabs(o->force.x);
    if (m > 5.0f)
    {
        float f = 5.0f / m;
        o->force.x *= f;
        o->force.z *= f;
    }
    m = (float)fabs(o->force.z);
    if (m > 5.0f)
    {
        float f = 5.0f / m;
        o->force.x *= f;
        o->force.z *= f;
    }
}

// Each object leans by its force and its last move (damped), the force the spring's pull back to upright, and its
// frame turns to the lean
// FUNCTION: GAME 0x58ead0
void C_scatter::AI(uint time)
{
    float dt = time * .001f;
    for (S_scatter_object *o = objects.begin(); o < objects.end(); o++)
    {
        S_vector prev = o->dir;
        o->dir += (o->dir - o->last_dir) * .93f + o->force * dt * dt;
        o->last_dir = prev;
        o->force = -o->dir * 20.0f * o->stiffness;
        o->dir.y = 1.0f;
        S_vector up = o->dir;
        up.y = 1.0f;
        S_vector forward, right;
        forward = up.Cross(S_vector(0.0f, 0.0f, 1.0f));
        right = forward.Cross(up);
        o->frame->SetDir1(right, up);
        o->frame->Update();
    }
}

// The file's static vector, which nothing uses: its $E pair and destructor are at 0x58eda0-0x58ede0 (its element type
// is a guess)
// GLOBAL: GAME 0x647878
static std::vector<S_scatter_object> unknown_647878;

// The file's initializers by their compiler names, which reccmp pairs only by name: the original's
// .CRT$XCU entries and what they call, in the table's order (tools/enames.py keeps the names current)
// SYNTHETIC: GAME 0x0047c330
// $E20

// SYNTHETIC: GAME 0x0055d0c0
// $E20

// SYNTHETIC: GAME 0x58edd0
// $E20

// SYNTHETIC: GAME 0x58ede0
// $E19

// SYNTHETIC: GAME 0x58f130
// $E29

// SYNTHETIC: GAME 0x58f150
// $E28
