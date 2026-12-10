// A file of the original without code of its own on the PC (its place is 0x460a20-0x460a4c, docs/game-files.md,
// between C_PhThings.cpp's and C_program.cpp's files in the link order): all that is left of it is the initializer of
// std::ctype<unsigned short>::id that ends every game file (0x6d8a48's guard, then the atexit of 0x404990). Nothing
// in the binary names it: the file's name is ours, and what was in it (code compiled out of the PC's build) isn't
// known. Its include lines show in the file compiled after it: C_program.cpp used this file's precompiled header
// (game/CMakeLists.txt), so they are C_program.cpp's first ones, in the order of that file's copies. The header ends at
// the pragma: made from include lines alone, it changes a template's code in C_program.cpp.

#include "mission/C_program.h"

#include <float.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "C_chunk.h"
#include "I3D_cache.h"
#include "IGraph/IGraph.h"

#include "mission/Mission.h"
#include "actors/g_inventory.h"
#include "tools.h"
#include "actors/C_actor.h"
#include "ui/g_loadsave.h"
#include "vehicles/C_Vehicle.h"
#include "vehicles/C_car.h"
#include "mission/C_recorder.h"
#include "camera/g_camera.h"
#include "ai/C_shvestky.h"
#include "mission/game.h"
#include "vehicles/C_car_ex.h"
#include "vehicles/C_wagon.h"
#include "actors/C_detector.h"
#include "ai/C_person_traffic.h"
#include "actors/C_door.h"
#include "actors/C_human.h"
#include "actors/C_player.h"
#include "ai/jp_ai_groups.h"
#include "ai/jp_ai_entity.h"

#pragma hdrstop

// The file's initializers by their compiler names, which reccmp pairs only by name: the original's
// .CRT$XCU entries and what they call, in the table's order (tools/enames.py keeps the names current)
// SYNTHETIC: GAME 0x460a20
// $E58

// SYNTHETIC: GAME 0x460a40
// $E57
