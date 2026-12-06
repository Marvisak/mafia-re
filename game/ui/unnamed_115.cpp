// A file of the original that has a global object and nothing else (the PC's file is the one at 0x60f8a0-0x60f9fc,
// docs/game-files.md, after unnamed_114.cpp's, before g_textdb.cpp's): an object at 0x6d7138, which nothing reads or
// writes but its constructor and Init, and the initializer of std::ctype<unsigned short>::id that ends every game
// file. A table of 64 entries of 0x34 bytes, a count (18) and two more members the constructor clears; Init clears the
// first count entries and gives each a random place (each entry's flag 2 keeps it as it is), its previous place the
// same and a pull of -0.0001 along y. The file's name, the object's and the members' are ours, and what the class was
// isn't known (PS2 has no such object). Its size is that to the next global (the text database, 0x6d8714). The
// constructor and Init are out of line in the original, so they are defined outside the class here (VC6 expands a
// function defined in its class), and after the object, whose initializers come before them.

#include <string>

#include <types.h>

float rnd();

// The entries' count and the number of them in use at first, and the flag that keeps an entry (the names are ours)
#define UNKNOWN_15DC_ENTRIES 64
#define UNKNOWN_15DC_USED 18
#define UNKNOWN_34_FLAG_KEEP 0x2
// How far an entry's random place is moved along y, and its pull along y
#define UNKNOWN_34_PLACE_Y 5.0f
#define UNKNOWN_34_PULL_Y -0.0001f

struct S_unknown_vec3
{
    float x, y, z;
};

// 0x34 bytes
struct S_unknown_34
{
    S_unknown_vec3 unknown_0;           // 0x0
    S_unknown_vec3 unknown_c;           // 0xc
    S_unknown_vec3 unknown_18;          // 0x18
    S_unknown_vec3 unknown_24;          // 0x24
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
            entries[i].unknown_0.x = 0.0f;
            entries[i].unknown_0.y = 0.0f;
            entries[i].unknown_0.z = 0.0f;
            entries[i].unknown_c.x = 0.0f;
            entries[i].unknown_c.y = 0.0f;
            entries[i].unknown_c.z = 0.0f;
            entries[i].unknown_18.x = 0.0f;
            entries[i].unknown_18.y = 0.0f;
            entries[i].unknown_18.z = 0.0f;
            entries[i].unknown_24.x = 0.0f;
            entries[i].unknown_24.y = 0.0f;
            entries[i].unknown_24.z = 0.0f;
        }
    }
    for (i = 0; i < count; i++)
    {
        if (!(entries[i].flags & UNKNOWN_34_FLAG_KEEP))
        {
            entries[i].unknown_0.x = rnd();
            entries[i].unknown_0.y = rnd() + UNKNOWN_34_PLACE_Y;
            entries[i].unknown_0.z = rnd();
            entries[i].unknown_c = entries[i].unknown_0;
            S_unknown_vec3 pull = {0.0f, UNKNOWN_34_PULL_Y, 0.0f};
            entries[i].unknown_24 = pull;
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
