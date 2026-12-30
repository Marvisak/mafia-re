// The AI's check builder (PS2 jp_ai_checkbuild.cpp, PS2's ai_check_builder; the PC's file is most likely the one at
// 0x4f8030-0x4f848c, docs/game-files.md), whose methods the PC's game calls on AIManager (the builder's object at its
// address). PS2's other functions of the file are in jp_ai_checkpoints.cpp's range on the PC. Last, before the file's
// end, the out-of-line copy of I3d_math.h's game-only operator*(float, S_vector) (0x4f8430), which something the
// linker dropped must have called.

#include "ai/jp_ai_main.h"

#include "actors/C_actor.h"
#include "collision/g_colls.h"

// Defined at the end of the file
extern S_vector Dir8TableN[8];

// The directions of Dir8TableN around pos with room within range: three lines each, along the direction and 0.25
// radians to either side, from pos; a direction's length is the average of their lengths (range where a line hits
// nothing). A direction has room, its bit set, where its length is at least the average of the eight less 0.25, the
// threshold, which goes to *threshold if given.
// FUNCTION: GAME 0x4f8030
uint ai_manager::TestSpace8RExt(S_vector &pos, float range, float *threshold)
{
    // The original's frame is 0x60; the unreferenced 8-byte slot makes VC6 allocate it (attempt/mafia-re 0x4f8030)
    volatile char frame_pad[0x8];
    frame_pad[0] = 0;
    uint space = 0;
    float sum = 0.0f;
    float lens[8];
    S_vector hit;
    S_vector dir;
    float len0, len1;
    uint i;
    const S_vector *dirs = Dir8TableN;
    float *lp = lens;
    for (i = 8; i != 0; i--, dirs++, lp++)
    {
        dir = *dirs * range;
        if (gifCollision.TestLineV(pos, dir, &hit, NULL, COLF_ALL, 0))
            len0 = (hit - pos).Magnitude();
        else
            len0 = range;
        RotateVect(dir, 0.25f);
        if (gifCollision.TestLineV(pos, dir, &hit, NULL, COLF_ALL, 0))
            len1 = (hit - pos).Magnitude();
        else
            len1 = range;
        RotateVect(dir, -0.5f);
        *lp = (len0 + len1
            + (gifCollision.TestLineV(pos, dir, &hit, NULL, COLF_ALL, 0) ? (hit - pos).Magnitude() : range))
            * 0.3334f;
    }
    for (i = 0; i < 8; i++)
        sum += lens[i];
    sum *= 0.125f;
    sum -= 0.25f;
    for (i = 0; i < 8; i++)
    {
        if (sum <= lens[i])
            space |= 1 << i;
    }
    if (threshold)
        *threshold = sum;
    return space;
}

// v turned about the y axis by the angle, as RotateDirNoNorm
// FUNCTION: GAME 0x4f8330
void ai_manager::RotateVect(S_vector &v, float angle)
{
    S_matrix m;
    m.Identity();
    float s = (float)sin(angle);
    float c = (float)cos(angle);
    m(0, 0) = m(2, 2) = c;
    m(2, 0) = -(m(0, 2) = s);
    v = v.RotateByMatrix(m);
}

// The number (0 to 7) of the Dir8TableN direction nearest to the horizontal direction dir: its angle from the first
// direction (+z), counted from the first one's left half
// FUNCTION: GAME 0x4f8390
uint ai_manager::GetOrientation(S_vector &dir)
{
    S_vector2 ref;
    ref.x = Dir8TableN[0].x;
    ref.y = Dir8TableN[0].z;
    S_vector2 flat;
    flat.x = dir.x;
    flat.y = dir.z;
    float len = flat.Magnitude();
    if (len > MRG_ZERO)
    {
        float r = 1.0f / len;
        flat.x *= r;
        flat.y *= r;
    }
    float angle = AngleTo2(flat, ref);
    if (angle < 0.0f)
        angle += 2.0f * PI;
    return (uint)((angle + PI / 8.0f) * (4.0f / PI));
}

// The horizontal plane's eight directions, unit and not (PS2 names, PS2's header statics, which tools.cpp's comment
// lists): the original's initializers of these two are this file's, before its marker, and nothing here but
// TestSpace8RExt and GetOrientation reads them (jp_ai_checkpoints.cpp's UP is the third). Their .bss is in their
// definition order, which VC6's hash of these names doesn't give (open).
// GLOBAL: GAME 0x646b40
S_vector Dir8TableN[8] = {
    S_vector(0.0f, 0.0f, 1.0f),
    S_vector(.70710678f, 0.0f, .70710678f),
    S_vector(1.0f, 0.0f, 0.0f),
    S_vector(.70710678f, 0.0f, -.70710678f),
    S_vector(0.0f, 0.0f, -1.0f),
    S_vector(-.70710678f, 0.0f, -.70710678f),
    S_vector(-1.0f, 0.0f, 0.0f),
    S_vector(-.70710678f, 0.0f, .70710678f),
};

// GLOBAL: GAME 0x646ba0
S_vector Dir8Table[8] = {
    S_vector(0.0f, 0.0f, 1.0f),
    S_vector(1.0f, 0.0f, 1.0f),
    S_vector(1.0f, 0.0f, 0.0f),
    S_vector(1.0f, 0.0f, -1.0f),
    S_vector(0.0f, 0.0f, -1.0f),
    S_vector(-1.0f, 0.0f, -1.0f),
    S_vector(-1.0f, 0.0f, 0.0f),
    S_vector(-1.0f, 0.0f, 1.0f),
};

// The file's initializers by their compiler names, which reccmp pairs only by name: the original's
// .CRT$XCU entries and what they call, in the table's order (tools/enames.py keeps the names current)
// SYNTHETIC: GAME 0x004bd670
// $E30

// SYNTHETIC: GAME 0x4f8460
// $E30

// SYNTHETIC: GAME 0x4f8480
// $E29
