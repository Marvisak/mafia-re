// The AI's check builder (PS2 jp_ai_checkbuild.cpp, PS2's ai_check_builder; the PC's file is most likely the one at
// 0x4f8030-0x4f848c, docs/game-files.md), whose methods the PC's game calls on AIManager (the builder's object at its
// address). PS2's other functions of the file are in jp_ai_checkpoints.cpp's range on the PC. Last, before the file's
// end, the out-of-line copy of I3d_math.h's game-only operator*(float, S_vector) (0x4f8430), which something the
// linker dropped must have called.

#include "ai/jp_ai_main.h"

#include "actors/C_actor.h"
#include "collision/g_colls.h"

// Defined in jp_ai_checkpoints.cpp
extern S_vector Dir8TableN[8];

// The directions of Dir8TableN around pos with room within range: three lines each, along the direction and 0.25
// radians to either side, from pos; a direction's length is the average of their lengths (range where a line hits
// nothing). A direction has room, its bit set, where its length is at least the average of the eight less 0.25, the
// threshold, which goes to *threshold if given.
// FUNCTION: GAME 0x4f8030
uint ai_manager::TestSpace8RExt(S_vector &pos, float range, float *threshold)
{
    uint space = 0;
    float sum = 0.0f;
    float lens[8];
    for (uint i = 0; i < 8; i++)
    {
        S_vector hit;
        float len0, len1, len2;
        S_vector dir;
        dir = Dir8TableN[i] * range;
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
        if (gifCollision.TestLineV(pos, dir, &hit, NULL, COLF_ALL, 0))
            len2 = (hit - pos).Magnitude();
        else
            len2 = range;
        lens[i] = (len2 + len1 + len0) * 0.3334f;
    }
    for (uint j = 0; j < 8; j++)
        sum += lens[j];
    float limit = sum * 0.125f - 0.25f;
    for (uint k = 0; k < 8; k++)
    {
        if (limit <= lens[k])
            space |= 1 << k;
    }
    if (threshold)
        *threshold = limit;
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
