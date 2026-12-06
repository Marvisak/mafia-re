// An empty file of the original (PS2 C_rail_traffic.cpp, which sorts here: the PC's file is the one at
// 0x482690-0x4826bc, docs/game-files.md, between C_racing_optimal_path.cpp's and C_railway.cpp's): it includes <string>
// and nothing else of it is left on the PC, so its only code is the initializer of std::ctype<unsigned short>::id that
// ends every game file (0x6d8a48's guard, then the atexit of 0x404990). PS2's file has the rail vehicles' traffic.

#include <string>

// The file's initializers by their compiler names, which reccmp pairs only by name: the original's
// .CRT$XCU entries and what they call, in the table's order (tools/enames.py keeps the names current)
// SYNTHETIC: GAME 0x482690
// $E19

// SYNTHETIC: GAME 0x4826b0
// $E18
