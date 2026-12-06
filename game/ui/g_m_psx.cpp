// An empty file of the original (PS2 g_m_psx.cpp, the PlayStation's menus of the memory card and controller, which sorts
// here: the PC's file is the one at 0x5e48f0-0x5e491c, docs/game-files.md, between g_m_func.cpp's and g_m_race.cpp's, a
// name the code doesn't settle): it includes <string> and nothing else of it is left on the PC, so its only code is the
// initializer of std::ctype<unsigned short>::id that ends every game file (0x6d8a48's guard, then the atexit of
// 0x404990).

#include <string>

// The file's initializers by their compiler names, which reccmp pairs only by name: the original's
// .CRT$XCU entries and what they call, in the table's order (tools/enames.py keeps the names current)
// SYNTHETIC: GAME 0x5e48f0
// $E19

// SYNTHETIC: GAME 0x5e4910
// $E18
