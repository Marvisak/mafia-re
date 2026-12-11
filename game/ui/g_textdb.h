#pragma once

#include "Main.h"

// The game's texts (PS2 G_TextDatabase, g_textdb.cpp): tables\textdb_<language>.def, which G_LoadSaveClass::
// LanguageSelect loads. The file holds the count of texts, a dword, then an id and an offset into the file for each
// text, the texts (zero-terminated) after them; LoadDatabase reads the whole file and turns the offsets into pointers.
// PS2's Transpose isn't on the PC.
class G_TextDatabase
{
public:
    // A text and its id (the struct's name is ours)
    struct S_text
    {
        uint id;
        char *text;
    };

private:
    char *data;                         // 0x0, the whole file
    uint num_texts;                     // 0x4
    S_text *texts;                      // 0x8, in the file, after the count and the dword

public:
    G_TextDatabase();
    ~G_TextDatabase();
    // Loads the file, false if there is none. PS2's has a second parameter, a bool it doesn't use.
    bool LoadDatabase(char *name);
    // Frees the file, at CloseSystem
    void Unload();
    // The text of an id, " " for an id it doesn't have
    char *GetText(uint id);
    // The same, NULL for an id it doesn't have
    char *GetTextOrNULL(uint id);
};

extern G_TextDatabase textDatabase;
