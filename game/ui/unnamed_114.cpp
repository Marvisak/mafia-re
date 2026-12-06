// A file of the original that has a global object and nothing else (the PC's file is the one at 0x60f830-0x60f89c,
// docs/game-files.md, between g_material.cpp's and g_textdb.cpp's): an object of 0x2508 bytes at 0x6d4c30, which nothing
// reads or writes but its constructor, and the initializer of std::ctype<unsigned short>::id that ends every game
// file. The file's name and the object's are ours, and what the class was isn't known (a 0x2500 byte table, then a
// count and a size 25: PS2 has no such object). The constructor is out of line in the original, so it is defined
// outside the class here (VC6 expands a function defined in its class), and after the object, whose initializers come
// before it.

#include <string>

#include <types.h>

// The table's size and the number the constructor sets (the names are ours)
#define UNKNOWN_2508_SIZE 0x2500
#define UNKNOWN_2508_DEFAULT 25

// 0x2508 bytes
struct S_unknown_2508
{
    uchar unknown_0[UNKNOWN_2508_SIZE]; // 0x0
    uint unknown_2500;                  // 0x2500, 0
    uint unknown_2504;                  // 0x2504, 25

    S_unknown_2508();
};

// GLOBAL: GAME 0x6d4c30
S_unknown_2508 unknown_6d4c30;

// FUNCTION: GAME 0x60f850
S_unknown_2508::S_unknown_2508()
{
    unknown_2500 = 0;
    unknown_2504 = UNKNOWN_2508_DEFAULT;
}

// The file's initializers by their compiler names, which reccmp pairs only by name: the original's
// .CRT$XCU entries and what they call, in the table's order (tools/enames.py keeps the names current)
// SYNTHETIC: GAME 0x60f830
// $E15

// SYNTHETIC: GAME 0x00448f10
// $E14

// SYNTHETIC: GAME 0x004990a0
// $E14

// SYNTHETIC: GAME 0x004f5dd0
// $E14

// SYNTHETIC: GAME 0x00538590
// $E14

// SYNTHETIC: GAME 0x005c2850
// $E14

// SYNTHETIC: GAME 0x60f840
// $E14

// SYNTHETIC: GAME 0x60f870
// $E22

// SYNTHETIC: GAME 0x60f890
// $E21
