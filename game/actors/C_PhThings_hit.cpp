// VC6 keeps the three-float constructor out of line in Hit, while other
// methods of C_PhThing inline it. Keep this rule local to this function.
#if _MSC_VER == 1200
#define GAME_S_VECTOR_CTOR_OUTOFLINE
#endif
#define GAME_S_VECTOR_NORMALIZE_SEPARATE_FACTOR
#include "actors/C_PhThings.h"

// Keeps the stroke's f + f scaling an out-of-line S_vector::operator*=(const float &) call, as the original body
// has at 0x45fcea; the depth-1 window inlines the wrapper but leaves its direct callee a call.
#pragma inline_depth(1)
static inline void sv_scale_double_site(S_vector *v, const float &s)
{
    *v *= s + s;
}
#pragma inline_depth()

// A hit wakes the thing up and pushes it: a shot or a stroke along dir at the position, an explosion away from the
// position, from a point of the thing moved along its axes by the side the push is on, so it spins
// FUNCTION: GAME 0x45f760
bool C_PhThing::Hit(int type, const S_vector &v1, const S_vector &v2, const S_vector &v3, float f, C_actor *act,
    uint u, I3D_frame *frm)
{
    SetActState(ACTSTATE_ACTIVE);
    still_time = 0;
    rest_time = 0.0f;
    S_vector impulse;
    S_vector point;
    switch (type)
    {
    case HIT_SHOT:
        impulse = v1;
        impulse.NormalizeWithFactor();
        impulse *= f * 0.5f;
        ExternalImpuls(impulse, v2);
        break;
    case HIT_STROKE:
    {
        impulse = v1;
        impulse.NormalizeWithFactor();
        sv_scale_double_site(&impulse, f);
        S_vector pos = v2;
        ExternalImpuls(impulse, pos);
        break;
    }
    case HIT_EXPLOSION:
        impulse = center - v2;
        impulse.NormalizeWithFactor();
        impulse *= f;
        point = center;
        if (dir_y.Dot(impulse) > 0.0f)
            point += dir_y * 0.025f;
        else
            point -= dir_y * 0.025f;
        if (v1.Dot(impulse) > 0.0f)
            point -= v1 * 0.06f;
        else
            point += v1 * 0.06f;
        if (dir_x.Dot(impulse) > 0.0f)
            point -= dir_x * 0.04f;
        else
            point += dir_x * 0.04f;
        ExternalImpuls(impulse, point);
        break;
    }
    return true;
}
