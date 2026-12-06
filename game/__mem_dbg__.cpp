// The memory debugger (PS2 __mem_dbg__.cpp, the first of PS2's game files in their alphabetical order): the original's
// first file (0x401000-0x40102c, docs/game-files.md) has no code but the initializer of std::ctype<unsigned short>::id,
// the marker that ends every file that includes <string>. A release build compiles the debugger out; PS2's file has
// nothing of its own either (its static initializer is the engine headers' statics, the same as every file's).
// As the first object it decides the order of the default libraries: the original's code has libcp's objects after
// LS3DF's thunks, then IJoy's and rw_data's thunks, then LIBC's (game/CMakeLists.txt), so the first object asked for
// the C++ library, IJoy and rw_data in that order, before the compiler's LIBC. The includes give those requests: <string>
// libcp's (USE_ANSI.H), ijoy.h IJoy's and rw_data.h rw_data's.

#include <string>

#include "ijoy.h"
#include "rw_data.h"

// The file's initializers by their compiler names, which reccmp pairs only by name: the original's
// .CRT$XCU entries and what they call, in the table's order (tools/enames.py keeps the names current)
// SYNTHETIC: GAME 0x00413d90
// $E19

// SYNTHETIC: GAME 0x00448f70
// $E19

// SYNTHETIC: GAME 0x004f8490
// $E19

// SYNTHETIC: GAME 0x401000
// $E19

// SYNTHETIC: GAME 0x00401030
// $E18

// SYNTHETIC: GAME 0x00413da0
// $E18

// SYNTHETIC: GAME 0x004f84a0
// $E18

// SYNTHETIC: GAME 0x0055cfa0
// $E18

// SYNTHETIC: GAME 0x0058edb0
// $E18

// SYNTHETIC: GAME 0x401020
// $E18
