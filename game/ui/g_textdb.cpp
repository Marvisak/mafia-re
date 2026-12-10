// The game's texts (PS2 g_textdb.cpp; the PC's file is the last one, at 0x60fa00-0x60fc2c, docs/game-files.md): the
// global's initializer, the constructor, the destructor, LoadDatabase, Unload, GetText and GetTextOrNULL. PS2's
// Transpose isn't on PC.

#include "ui/g_textdb.h"

#include "rw_data.h"

// The file's head before the ids and offsets, the count and a dword (the name is ours)
#define TEXTDB_HEAD_SIZE 8

// GLOBAL: GAME 0x6d8714
G_TextDatabase textDatabase;

// FUNCTION: GAME 0x60fa40
G_TextDatabase::G_TextDatabase()
{
    data = NULL;
}

// FUNCTION: GAME 0x60fa50
G_TextDatabase::~G_TextDatabase()
{
    if (data)
        delete[] data;
}

// FUNCTION: GAME 0x60fa60
bool G_TextDatabase::LoadDatabase(char *name)
{
    if (!name)
        return false;
    int file = dtaOpen(name, false);
    if (file < 0)
        return false;
    if (data)
        delete[] data;
    data = NULL;
    num_texts = 0;
    int size = dtaSeek(file, 0, SEEK_END);
    dtaSeek(file, 0, SEEK_SET);
    data = new char[size + 1];
    dtaRead(file, data, size);
    dtaClose(file);
    num_texts = *(uint *)data;
    texts = (S_text *)(data + TEXTDB_HEAD_SIZE);
    for (uint i = 0; i < num_texts; i++)
        texts[i].text += (uint)data;
    return true;
}

// FUNCTION: GAME 0x60fb10
void G_TextDatabase::Unload()
{
    if (data)
        delete[] data;
    data = NULL;
    num_texts = 0;
}

// A binary search of the ids, which the file has in ascending order, in steps of powers of two from the largest under
// the count (4096 at most), the last ones' from the end. PS2's is the same.
// FUNCTION: GAME 0x60fb40
char *G_TextDatabase::GetText(uint id)
{
    uint step = 0x1000;
    while (step && step > num_texts)
        step >>= 1;
    if (step)
    {
        uint pos = texts[step].id < id ? num_texts - step - 1 : 0;
        step >>= 1;
        while (step)
        {
            uint i = pos + step;
            step >>= 1;
            if (texts[i].id <= id)
                pos = i;
        }
        if (texts[pos + step].id == id)
            return texts[pos + step].text;
    }
    // STRING: GAME 0x638390
    return " ";
}

// GetText's search, but its first step also takes an equal id to the end
// FUNCTION: GAME 0x60fba0
char *G_TextDatabase::GetTextOrNULL(uint id)
{
    uint step = 0x1000;
    while (step && step > num_texts)
        step >>= 1;
    if (step)
    {
        uint pos = texts[step].id <= id ? num_texts - step - 1 : 0;
        step >>= 1;
        while (step)
        {
            uint i = pos + step;
            step >>= 1;
            if (texts[i].id <= id)
                pos = i;
        }
        if (texts[pos + step].id == id)
            return texts[pos + step].text;
    }
    return NULL;
}

// The file's initializers by their compiler names, which reccmp pairs only by name: the original's
// .CRT$XCU entries and what they call, in the table's order (tools/enames.py keeps the names current)
// SYNTHETIC: GAME 0x60fa20
// $E16

// SYNTHETIC: GAME 0x60fa30
// $E15

// SYNTHETIC: GAME 0x60fc00
// $E24

// SYNTHETIC: GAME 0x60fc20
// $E23
