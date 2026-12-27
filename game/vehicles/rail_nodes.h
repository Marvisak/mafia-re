#pragma once

#include "tools.h"

#if defined(_MSC_VER) && _MSC_VER == 1200
// Keep the load of the node array separate from the path lookup in FillCurve and wagon AI.
// Read VC6's begin pointer by reference, without casting the vector to a derived type.
struct S_rail_nodes : std::vector<uint>
{
    static uint *const volatile &Read(const std::vector<uint> &list)
    {
        return list.*(&S_rail_nodes::_First);
    }
};
#endif
