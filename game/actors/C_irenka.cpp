// PS2's C_irenka (PS2 C_irenka.cpp; the PC's file is the one at 0x445850-0x44602c, docs/game-files.md): the road
// block's spike strip, in PS2's order, with the PC's Activate after Deactivate.

#include "actors/C_irenka.h"

#include "ai/road_web.h"
#include "mission/Mission.h"

#include <stdlib.h>
#include <string.h>

// FUNCTION: GAME 0x445850
C_irenka::C_irenka()
{
    type = ACTOR_IRENKA;
}

// Declared, empty: it stores the vtable again before the base's
// FUNCTION: GAME 0x4458a0
C_irenka::~C_irenka()
{
}

// The strip has nothing to do: it goes inactive at once
// FUNCTION: GAME 0x4458b0
void C_irenka::AI(uint time)
{
    SetActState(ACTSTATE_INACTIVE);
}

// The collision of the frame's box, narrowed to 0.1 across and 1 high, its sphere around that box (half the
// diagonal times the largest scale) half a unit up, and the strip's line along the frame's z axis through the box
// FUNCTION: GAME 0x4458c0
void C_irenka::GameInit()
{
    C_actor::GameInit();
    road_block = false;
    memset(&coll, 0, sizeof(coll));
    coll.type = DYNCOLL_OBB;
    coll.frame = frame;
    coll.owner = this;
    I3D_bvolume bvol;
    frame->GetHRBoundVolume(bvol);
    bvol.bbox.min.x = -.05f;
    bvol.bbox.max.x = .05f;
    bvol.bbox.min.y = 0.0f;
    bvol.bbox.max.y = 1.0f;
    coll.bbox = bvol.bbox;
    S_vector scale = frame->GetWorldScale();
    float mx = Max(scale.x, Max(scale.y, scale.z));
    ((I3D_bsphere &)coll.bsphere).radius = (bvol.bbox.max - bvol.bbox.min).Magnitude() * mx * .5f;
    ((I3D_bsphere &)coll.bsphere).pos = bvol.bsphere.pos;
    ((I3D_bsphere &)coll.bsphere).pos.y += .5f;
    ((I3D_bsphere &)coll.bsphere).pos *= frame->GetMatrix();
    coll.flags = DYNCOLLF_BOX;
    coll.matrix = (S_matrix *)&frame->GetMatrix();
    inv_matrix = *coll.matrix;
    inv_matrix.Invert();
    coll.inv_matrix = &inv_matrix;
    gifCollision.DynInsert(&coll);
    S_vector start(0.0f, 0.0f, bvol.bbox.min.z), end(0.0f, 0.0f, bvol.bbox.max.z);
    start *= frame->GetMatrix();
    end *= frame->GetMatrix();
    // As PS2's, which stores each of the two twice: line_start's y and line_end's x stay unset here (Activate sets all
    // four)
    line_start.x = start.x;
    line_start.x = start.x;
    line_end.y = end.z;
    line_end.y = end.z;
    SetNotSaved(true);
}

// A road block's strip takes its frame with it
// FUNCTION: GAME 0x445b70
void C_irenka::GameDone()
{
    C_actor::GameDone();
    if (road_block)
    {
        frame->LinkTo(NULL, 0);
        frame->Release();
    }
    gifCollision.DynErase(&coll);
}

// FUNCTION: GAME 0x445bb0
void C_irenka::Deactivate()
{
    if (frame)
    {
        frame->LinkTo(NULL, 0);
        frame->SetOn(false);
    }
    gifCollision.DynErase(&coll);
}

// FUNCTION: GAME 0x445be0
void C_irenka::Activate()
{
    if (frame)
    {
        act_mission->GetScene()->SetFrameSector(frame);
        frame->SetOn(true);
        I3D_bvolume bvol;
        frame->GetHRBoundVolume(bvol);
        S_vector start(0.0f, 0.0f, bvol.bbox.min.z), end(0.0f, 0.0f, bvol.bbox.max.z);
        start *= frame->GetMatrix();
        end *= frame->GetMatrix();
        line_start.x = start.x;
        line_start.y = start.z;
        line_end.x = end.x;
        line_end.y = end.z;
    }
    // Outside the frame's test, as the original
    I3D_bvolume bvol;
    frame->GetHRBoundVolume(bvol);
    inv_matrix = *coll.matrix;
    inv_matrix.Invert();
    ((I3D_bsphere &)coll.bsphere).pos = bvol.bsphere.pos;
    ((I3D_bsphere &)coll.bsphere).pos.y += .5f;
    ((I3D_bsphere &)coll.bsphere).pos *= frame->GetMatrix();
    gifCollision.DynInsert(&coll);
}

// The linker folded it with C_pumper's, the same code
// FUNCTION: GAME 0x47c760 FOLDED
bool C_irenka::Init(I3D_frame *frm)
{
    if (!frm)
        return false;
    return C_actor::Init(frm) ? true : false;
}

// The linker's folded empty function of the out-of-line kind (0x4ab130)
void C_irenka::Update(uint time)
{
}

// The linker's folded empty function of the out-of-line kind (0x4ab130)
void C_irenka::NetDirect(uint time)
{
}

// The linker's folded copy of the out-of-line kind (0x4aa430)
int C_irenka::SaveGameGetSize()
{
    return 0;
}

// The linker's folded copies of the out-of-line kind (0x4aa440)
bool C_irenka::SaveGameSave(void **buf)
{
    return true;
}

bool C_irenka::SaveGameLoad(void **buf)
{
    return true;
}

// The crossing of the two lines, then its parameter on each, along the axis each line runs more along. VC6's abs is
// the int one, so the axes are compared by their truncated lengths (PS2's by their lengths). A move without z whose
// truncated x is 0 counts as a crossing.
// FUNCTION: GAME 0x445da0
bool C_irenka::ZapichameSi(const S_vector &from, const S_vector &to)
{
    S_vector2 p(from.x, from.z), q(to.x, to.z);
    S_vector2 d = q - p;
    if (d.Square() < .01f)
    {
        d.Normalize();
        d *= .1f;
    }
    S_vector2 e = line_end - line_start;
    if (!q.Intersection(line_start, e, p, d))
        return false;
    S_vector2 r = q - line_start;
    float t;
    // The range test is written in each branch (the bytes: written once after them it compiles differently)
    if ((float)abs(e.x) > (float)abs(e.y))
    {
        t = r.x / e.x;
        if (t < 0.0f || t > 1.0f)
            return false;
    }
    else
    {
        t = r.y / e.y;
        if (t < 0.0f || t > 1.0f)
            return false;
    }
    r = q - p;
    if ((float)abs(d.x) > (float)abs(d.y))
        t = r.x / d.x;
    else if (d.y != 0.0f)
        t = r.y / d.y;
    else
        return true;
    if (t < 0.0f || t > 1.0f)
        return false;
    return true;
}

// The file's initializers by their compiler names, which reccmp pairs only by name: the original's
// .CRT$XCU entries and what they call, in the table's order (tools/enames.py keeps the names current)
// SYNTHETIC: GAME 0x446000
// $E24

// SYNTHETIC: GAME 0x446020
// $E23
