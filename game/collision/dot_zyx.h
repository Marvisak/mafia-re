#pragma once

#include "I3D/I3d_math.h"

// Plane offsets at 0x416b06 and the vehicle contacts at 0x5d6659, 0x5d68a0
// and 0x5d6b3d use Z and Y before X. A different sum can change a hit at
// single precision. The other TestPanak2 uses a different order for the head.
static __forceinline float PlaneDotZYX(const S_vector &a, const S_vector &b)
{
    float dot = a.z * b.z;
    dot += a.y * b.y;
    return dot + a.x * b.x;
}
