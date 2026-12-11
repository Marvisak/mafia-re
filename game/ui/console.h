#pragma once

#include "Main.h"

#include <vector>

class ITexture;

// A character of the console's font, 0x14 bytes of fnt_matrix.bin (names ours, from C_console::Render, which takes each
// quad's texture coordinates from the rectangle)
struct S_font_char {
    float left, top, right, bottom;     // its rectangle in editfont.bmp, in texture coordinates
    float width;                        // its advance, in units of the text's height
};

// Creates the font's texture from editfont.bmp, its alpha from the same file, and reads the characters' rectangles
// from fnt_matrix.bin (PS2 console.cpp)
void CreateFontTexture(ITexture **texture);
// Loads the console's font (PS2 console.cpp), which InitSystem does once
void ConsolesInit();
// Releases the font (PS2 console.cpp), at CloseSystem
void ConsolesDone();
// Draws the registered consoles over the frame, the last registered first, without the z-buffer, the characters'
// transparent texels tested away (PS2 name; the scene's callback calls it)
void ConsoleRender();

// A line of a console (PS2's name, the same 0x1c bytes; the members' names are ours, after PS2's C_console::OutText,
// which stores its arguments there)
struct S_console_line
{
    char *text;                         // 0x0, a copy, new[]
    int r, g, b;                        // 0x4, the line's color, or -1 each for the console's
    int id;                             // 0x10, OutText's: a line with the last line's id replaces it (-1 for none)
    // 0x14, a place of the line's own relative to the screen, which takes no line of the console's; none where x isn't
    // above 0 (PS2's OutText stores -1)
    float x, y;
};

// A console of lines on the screen (PS2 C_console), 0x3c bytes; C_game has two. The members' names are ours, after what
// C_game::Init sets and what Render reads.
class C_console
{
    friend class C_game;
private:
    std::vector<S_console_line> text_lines; // 0x0
    int r, g, b;                        // 0x10, the text's color
    float x, y;                         // 0x1c, the position, relative to the screen
    float sx;                           // 0x24, the characters' height, relative to the screen's
    float sy;                           // 0x28, the lines' spacing, relative to the screen's height
    int lines;                          // 0x2c, how many lines it shows
    int time;                           // 0x30, how long a line stays, in ms
    // The time Tick has counted towards removing the first line, faster the more lines there are (unsigned: Tick adds
    // to it as a 64-bit value)
    uint elapsed;                       // 0x34
    bool upwards;                       // 0x38, the lines go up from a line above y
    bool right_aligned;                 // 0x39, the lines end at x
    bool reversed;                      // 0x3a, the last line first

public:
    // White lines of the tenth of the screen's size at its corner, 100 of them for a second each (PS2's the same)
    C_console();
    ~C_console();
    // Forgets the lines (PS2 name)
    void Clear();
    // The lines by the time passed, which C_game::Tick calls (PS2 name)
    void Tick(uint time);
    // Draws the lines that are on the screen (PS2 name), into the vertex buffer it shares with the other consoles
    void Render();

    // Accessors for the code outside the class (the names are ours): inline at every call, no copy of them is left
    void SetR(int value)
    {
        r = value;
    }
    void SetG(int value)
    {
        g = value;
    }
    void SetB(int value)
    {
        b = value;
    }
    void SetX(float value)
    {
        x = value;
    }
    void SetY(float value)
    {
        y = value;
    }
    void SetSx(float value)
    {
        sx = value;
    }
    void SetSy(float value)
    {
        sy = value;
    }
    void SetTime(int value)
    {
        time = value;
    }
    void SetUpwards(bool b)
    {
        upwards = b;
    }
    void SetRightAligned(bool b)
    {
        right_aligned = b;
    }
};

// A registered console (PS2's name; the members' names are ours), 0xc bytes: ConsoleReg counts the registrations
struct S_con_register
{
    C_console *console;
    uint flags;                         // 0x4, CONREG_*
    int count;                          // 0x8
};

// S_con_register's flags, ConsoleReg's (the names are ours). PS2's 4 draws the HUD's console, which the PC doesn't have.
#define CONREG_CLEAR 0x1                // cleared once drawn: its lines last a frame
#define CONREG_RENDER 0x2               // drawn also while _is_on_ is off

// Registers a console with CONREG_* flags in _consoles, and takes it out (PS2 names): a console registered twice needs
// two ConsoleUnRegs, the last one clears it
void ConsoleReg(C_console *console, uint flags);
void ConsoleUnReg(C_console *console);
