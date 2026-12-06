// A file of the original that has no code but header statics' initializers (the PC's file is the one at
// 0x55cf40-0x55d3bf, docs/game-files.md, between road_web.cpp's and tools.cpp's: the zero vector's initializer 0x55cf40
// and the marker 0x55cf70 come first, the three tables' follow at 0x55cfa0): the
// engine's zero vector (0x646ee0) and PS2's direction tables, which nothing reads, and the initializer of
// std::ctype<unsigned short>::id that ends every game file. The initializers are the original's in the order of the
// table (the zero vector, then the tables), and with no code of its own the file looks like the one that makes a
// precompiled header (/Yc, a stdafx.cpp: such a file sorts here and gets every header static); the file's name is
// ours, and so are the zero vector's (the engine's header has one of this name that the game's files don't get).
// The original's .bss has the zero vector among the tables in one hash order: Dir8Table (72), Dir16Table (258),
// the vector and Dir8TableN (275 both, the vector first), as one object's, which tools/bsshash.py reproduces but for
// the vector and Dir8TableN's order (open).

#include "zero_vector.h"

#include <string>

// GLOBAL: GAME 0x646ef0
static S_vector Dir8TableN[8] = {
    S_vector(0.0f, 0.0f, 1.0f),
    S_vector(.70710678f, 0.0f, .70710678f),
    S_vector(1.0f, 0.0f, 0.0f),
    S_vector(.70710678f, 0.0f, -.70710678f),
    S_vector(0.0f, 0.0f, -1.0f),
    S_vector(-.70710678f, 0.0f, -.70710678f),
    S_vector(-1.0f, 0.0f, 0.0f),
    S_vector(-.70710678f, 0.0f, .70710678f),
};

// GLOBAL: GAME 0x646dc0
static S_vector Dir8Table[8] = {
    S_vector(0.0f, 0.0f, 1.0f),
    S_vector(1.0f, 0.0f, 1.0f),
    S_vector(1.0f, 0.0f, 0.0f),
    S_vector(1.0f, 0.0f, -1.0f),
    S_vector(0.0f, 0.0f, -1.0f),
    S_vector(-1.0f, 0.0f, -1.0f),
    S_vector(-1.0f, 0.0f, 0.0f),
    S_vector(-1.0f, 0.0f, 1.0f),
};

// GLOBAL: GAME 0x646e20
static S_vector Dir16Table[16] = {
    S_vector(0.0f, 0.0f, 1.0f),
    S_vector(.5f, 0.0f, 1.0f),
    S_vector(1.0f, 0.0f, 1.0f),
    S_vector(1.0f, 0.0f, .5f),
    S_vector(1.0f, 0.0f, 0.0f),
    S_vector(1.0f, 0.0f, -.5f),
    S_vector(1.0f, 0.0f, -1.0f),
    S_vector(.5f, 0.0f, -1.0f),
    S_vector(0.0f, 0.0f, -1.0f),
    S_vector(-.5f, 0.0f, -1.0f),
    S_vector(-1.0f, 0.0f, -1.0f),
    S_vector(-1.0f, 0.0f, -.5f),
    S_vector(-1.0f, 0.0f, 0.0f),
    S_vector(-1.0f, 0.0f, .5f),
    S_vector(-1.0f, 0.0f, 1.0f),
    S_vector(-.5f, 0.0f, 1.0f),
};

// The file's initializers by their compiler names, which reccmp pairs only by name: the original's
// .CRT$XCU entries and what they call, in the table's order (tools/enames.py keeps the names current)
// SYNTHETIC: GAME 0x55cf40
// $E2

// SYNTHETIC: GAME 0x55cf50
// $E1

// SYNTHETIC: GAME 0x55cf70
// $E31

// SYNTHETIC: GAME 0x55cf90
// $E30
