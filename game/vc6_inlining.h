#pragma once

// VC6 considers a guarded inline call before folding the constant zero
// argument. This keeps later calls out of line. The count is specific to
// the surrounding function.
// The argument and the vector operations disappear in an optimized build.
#if defined(_MSC_VER) && _MSC_VER == 1200
static inline void AdjustVC6Inlining(int n)
{
    if (n)
    {
        S_vector v(0.0f, 0.0f, 0.0f);
        v.Normalize();
    }
}

#define VC6_INLINE_COST_1 AdjustVC6Inlining(0);
#define VC6_INLINE_COST_2 VC6_INLINE_COST_1 VC6_INLINE_COST_1
#define VC6_INLINE_COST_3 VC6_INLINE_COST_2 VC6_INLINE_COST_1
#define VC6_INLINE_COST_4 VC6_INLINE_COST_2 VC6_INLINE_COST_2
#define VC6_INLINE_COST_5 VC6_INLINE_COST_4 VC6_INLINE_COST_1
#define VC6_INLINE_COST_6 VC6_INLINE_COST_4 VC6_INLINE_COST_2
#define VC6_INLINE_COST_7 VC6_INLINE_COST_6 VC6_INLINE_COST_1
#define VC6_INLINE_COST_10 VC6_INLINE_COST_5 VC6_INLINE_COST_5
#define VC6_LIMIT_INLINING(count) VC6_INLINE_COST_##count
#else
#define VC6_LIMIT_INLINING(count) ((void)0)
#endif
