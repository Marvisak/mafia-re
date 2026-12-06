#pragma once

#include "I3D/I3d_math.h"

// The engine's zero vector for the game's files that have one (PS2's name; the header's name is ours). Every file that
// includes this header gets its own copy and its own initializer, which nothing reads, as every engine file gets one
// from I3D/I3d_math.h (there under LS3DF_EXPORTS, since the game's other files have none). The original's initializer
// tables show a copy, first in each file, only in the file at 0x55cf40 (unnamed_71.cpp), C_recorder.cpp and
// C_cutscene_records.cpp, so only they include it. Open: C_recorder's copy lies after cutscene in the original's .bss,
// where this name's bucket (275) puts it before (that file's .bss order is open for all_actors too).
static S_vector ZeroSVector(0.0f, 0.0f, 0.0f);

// Every file's copy in the original, in link order. reccmp pairs globals of one name with ours in address order
// (without a warning), so all of them are annotated: one left out would give each file after it the next file's.

// unnamed_71.cpp
// GLOBAL: GAME 0x646ee0
// ZeroSVector

// C_recorder.cpp
// GLOBAL: GAME 0x647a2c
// ZeroSVector

// C_cutscene_records.cpp
// GLOBAL: GAME 0x647f38
// ZeroSVector
