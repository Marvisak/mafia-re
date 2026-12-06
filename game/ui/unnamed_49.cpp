// An empty file of the original (the PC's file is the one at 0x4f6a30-0x4f6a5c, docs/game-files.md, between console.cpp's and jp_ai_actor_history.cpp's files in
// the link order): it includes <string> and nothing else of it is left, so its only code is the initializer of
// std::ctype<unsigned short>::id that ends every game file (0x6d8a48's guard, then the atexit of 0x404990). Nothing
// in the binary names it: the file's name is ours, and what was in it (a header's classes, code compiled out of
// the PC's build) isn't known.

#include <string>

// The file's initializers by their compiler names, which reccmp pairs only by name: the original's
// .CRT$XCU entries and what they call, in the table's order (tools/enames.py keeps the names current)
// SYNTHETIC: GAME 0x4f6a30
// $E19

// SYNTHETIC: GAME 0x4f6a50
// $E18
