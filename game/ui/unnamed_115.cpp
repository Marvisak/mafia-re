// A file of the original that has a global object and nothing else (the PC's file is the one at 0x60f8a0-0x60f9fc,
// docs/game-files.md, after unnamed_114.cpp's, before g_textdb.cpp's): an object at 0x6d7138, which nothing reads or
// writes but its constructor and Init, and the initializer of std::ctype<unsigned short>::id that ends every game
// file. A table of 64 entries of 0x34 bytes, a count (18) and two more members the constructor clears; Init clears the
// first count entries and gives each a random place (each entry's flag 2 keeps it as it is), its previous place the
// same and a pull of -0.0001 along y. The file's name, the object's and the members' are ours, and what the class was
// isn't known (PS2 has no such object). Its size is that to the next global (the text database, 0x6d8714). The
// constructor and Init are out of line in the original, so they are defined outside the class here (VC6 expands a
// function defined in its class), and after the object, whose initializers come before them. The entries' vectors are
// the engine's S_vector, which Init clears through Zero(): written out member by member, VC6 walks the first loop's
// entries from another member (entry + 4, the original's entry + 0x14).

#include <string>

#include <types.h>

#include "I3D/I3d_math.h"

float rnd();

// The entries' count and the number of them in use at first, and the flag that keeps an entry (the names are ours)
#define UNKNOWN_15DC_ENTRIES 64
#define UNKNOWN_15DC_USED 18
#define UNKNOWN_34_FLAG_KEEP 0x2
// How far an entry's random place is moved along y, and its pull along y
#define UNKNOWN_34_PLACE_Y 5.0f
#define UNKNOWN_34_PULL_Y -0.0001f

// 0x34 bytes (the members' names are guesses)
struct S_unknown_34
{
    S_vector pos;                       // 0x0
    S_vector prev_pos;                  // 0xc
    S_vector unknown_18;                // 0x18
    S_vector pull;                      // 0x24
    uchar flags;                        // 0x30
    uchar unknown_31[3];
};

// 0x15dc bytes
struct S_unknown_15dc
{
    S_unknown_34 entries[UNKNOWN_15DC_ENTRIES]; // 0x0
    uint count;                         // 0xd00, 18
    uchar unknown_d04[0x800];           // 0xd04
    uint unknown_1504;                  // 0x1504, 0
    uchar unknown_1508[0xc];            // 0x1508
    uint unknown_1514;                  // 0x1514, 0
    uchar unknown_1518[0xc4];           // 0x1518

    S_unknown_15dc();
    void Init();
};

// GLOBAL: GAME 0x6d7138
S_unknown_15dc unknown_6d7138;

// FUNCTION: GAME 0x60f8c0
S_unknown_15dc::S_unknown_15dc()
{
    count = UNKNOWN_15DC_USED;
    unknown_1504 = 0;
    unknown_1514 = 0;
    Init();
}

// FUNCTION: GAME 0x60f8f0
void S_unknown_15dc::Init()
{
    uint i;
    for (i = 0; i < count; i++)
    {
        if (!(entries[i].flags & UNKNOWN_34_FLAG_KEEP))
        {
            entries[i].pos.Zero();
            entries[i].prev_pos.Zero();
            entries[i].unknown_18.Zero();
            entries[i].pull.Zero();
        }
    }
    for (i = 0; i < count; i++)
    {
        if (!(entries[i].flags & UNKNOWN_34_FLAG_KEEP))
        {
            entries[i].pos.x = rnd();
            entries[i].pos.y = rnd() + UNKNOWN_34_PLACE_Y;
            entries[i].pos.z = rnd();
            entries[i].prev_pos = entries[i].pos;
            entries[i].pull = S_vector(0.0f, UNKNOWN_34_PULL_Y, 0.0f);
        }
    }
}

// The file's initializers by their compiler names, which reccmp pairs only by name: the original's
// .CRT$XCU entries and what they call, in the table's order (tools/enames.py keeps the names current)
// SYNTHETIC: GAME 0x60f8a0
// $E15

// SYNTHETIC: GAME 0x60f8b0
// $E14

// SYNTHETIC: GAME 0x60f9d0
// $E22

// SYNTHETIC: GAME 0x60f9f0
// $E21
