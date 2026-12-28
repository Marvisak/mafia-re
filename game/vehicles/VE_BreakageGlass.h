#pragma once

#include "Main.h"

#include <vector>

#include "I3D/I3d_math.h"

class I3D_frame;
class I3D_material;
class I3D_object;
struct I3D_vertex;

// A piece of a broken pane (PS2 S_DICE_OBJ, most likely), 0x34 bytes (PS2's 0x40). The names are ours. Its frame,
// which Done releases, falls, bounces off the ground below it and is laid on it.
struct S_DICE_OBJ
{
    I3D_frame *frame;                   // 0x0 (PS2 0x30)
    S_vector velocity;                  // 0x4 (PS2 0x0)
    float roll;                         // 0x10 (PS2 0x34), SetDir's
    float roll_speed;                   // 0x14 (PS2 0x38), per second
    S_vector ground;                    // 0x18 (PS2 0x10), the point below the piece (TestLineV's), raised 5 cm
    S_vector ground_normal;             // 0x24 (PS2 0x20), its normal
    bool active;                        // 0x30 (PS2 0x3c), cleared once the piece lies on the ground or falls away
    bool falling;                       // 0x31 (PS2 0x3d), cleared once it bounces slower than 2 m/s
    bool ground_tested;                 // 0x32 (PS2 0x3e), ground found; cleared at each bounce
};

// A broken pane's pieces (PS2 S_DICE, VE_BreakageGlass.cpp), 0x18 bytes: the frames Done unlinks and releases, and the
// pieces (PS2 keeps both as arrays with their counts, 0x10 bytes). Its constructor is the compiler's: the vector's.
struct S_DICE
{
    std::vector<I3D_frame *> frames;    // 0x0 (PS2 0x0, with its count at 0x4)
    S_DICE_OBJ *objs;                   // 0x10 (PS2 0x8)
    int num_objs;                       // 0x14 (PS2 0xc)
};

// Makes a pane whose pieces are all out a single object again, before it goes into the pool (PS2 name, the file's
// first function)
bool PrepareGlassSingleObject(S_DICE &dice);

// The breaking of plain glass (PS2 C_Break_plain_glass, VE_BreakageGlass.cpp; the PC's file is the one at
// 0x5605c0-0x56488c, which has its methods), the game's 0x208, 0x38 bytes. PS2's has its gravity before the vectors.
// Its constructor and destructor are the compiler's. The members' names are ours.
class C_Break_plain_glass
{
public:
    // PS2 names: C_game's Init and Done call them. Init takes how many panes the pool holds (PS2's takes it unused)
    bool Init(int num);
    // Releases the frames and the pieces and forgets them
    bool Done();
    // The broken panes' pieces by the time passed, which C_game::Tick calls (PS2 name)
    void Tick(uint time);
    // The frame's glass broken along dir, with the sound of the file (PS2 name; the parameters' names are ours)
    void BreakGlass(I3D_frame *frm, const S_vector *dir, const char *sound, bool keep_frame);
    // The frame's mesh cut into pieces (PS2 name; the parameters' names are ours)
    bool CutMesh(I3D_frame *frm, std::vector<I3D_triface> *faces, std::vector<I3D_vertex> *verts, I3D_material *mat,
        S_matrix &m);
    // A piece's object from its faces and vertices (PS2 name; the parameters' names are ours)
    bool PrepareObject(int num, std::vector<I3D_triface> *faces, std::vector<I3D_vertex> *verts, I3D_material *mat,
        I3D_object *obj);

private:
    std::vector<I3D_frame *> frames;    // 0x0 (PS2 0x10, gif::vector<I3D_frame *>)
    std::vector<S_DICE> dices;          // 0x10 (PS2 0x1c)
    S_DICE *pool;                       // 0x20, Init's array (PS2 0x28, which Init clears)
    int pool_last;                      // 0x24 (PS2 0x2c), the slot the last pane went into; Init sets it to the
                                        // pool's size, so the first goes into 0
    int pool_size;                      // 0x28 (PS2 0x30)
    S_vector gravity;                   // 0x2c (PS2 0x0), downwards, set by Init
};

// The pieces' compiler-generated constructor, which Init's new calls, and assignment, which Done's clear calls (Init's
// inlines it, calling the frames' assignment, this file's copy, which the linker folded with the other vectors of
// pointers')
// SYNTHETIC: GAME 0x560f20
// ??0S_saved_code@C_program@@QAE@XZ

// SYNTHETIC: GAME 0x562000
// S_DICE::operator=

// TEMPLATE: GAME 0x563b40
// std::vector<float,std::allocator<float> >::operator=

// The panes' insert(P, n, x), which BreakGlass's push_back of a pane calls out of line, and the copy constructor's
// _Construct it calls for each element (S_DICE's, inlined)
// TEMPLATE: GAME 0x5640d0
// ?insert@?$vector@US_DICE@@V?$allocator@US_DICE@@@std@@@std@@QAEXPAUS_DICE@@IABU3@@Z

// TEMPLATE: GAME 0x564770
// ?_Construct@std@@YIXPAUS_DICE@@ABU2@@Z

// Its destructor's copy, which the game's destructor and its constructor's unwinding call (Mission.cpp's range)
// SYNTHETIC: GAME 0x5483d0
// ??1C_Break_plain_glass@@QAE@XZ

// The frames' allocator's destroy, which that destructor calls out of line: an empty ret 4, folded, the original's the
// copy of the range at 0x401030 (docs/game-files.md)
// TEMPLATE: GAME 0x403db0
// std::allocator<S_cache_model_one>::destroy

// The vertices' insert(P, x), which CutMesh's push_back and insert call out of line, with its size and _Construct
// (its insert(P, 1, x) is C_railway.cpp's copy at 0x498cc0)
// TEMPLATE: GAME 0x563cf0
// ?insert@?$vector@UI3D_vertex@@V?$allocator@UI3D_vertex@@@std@@@std@@QAEPAUI3D_vertex@@PAU3@ABU3@@Z

// TEMPLATE: GAME 0x563e90
// ?size@?$vector@US_box_placement_temp@C_game@@V?$allocator@US_box_placement_temp@C_game@@@std@@@std@@QBEIXZ

// The faces' insert(P, x), which push_back calls out of line; CutMesh's own calls inline it, leaving its insert(P, 1, x)
// out of line
// TEMPLATE: GAME 0x563eb0
// ?insert@?$vector@UI3D_triface@@V?$allocator@UI3D_triface@@@std@@@std@@QAEPAUI3D_triface@@PAU3@ABU3@@Z

// TEMPLATE: GAME 0x5640b0
// ?size@?$vector@UI3D_triface@@V?$allocator@UI3D_triface@@@std@@@std@@QBEIXZ

// TEMPLATE: GAME 0x5643d0
// ?insert@?$vector@UI3D_triface@@V?$allocator@UI3D_triface@@@std@@@std@@QAEXPAUI3D_triface@@IABU3@@Z

// TEMPLATE: GAME 0x5646d0
// ?_Ucopy@?$vector@UI3D_triface@@V?$allocator@UI3D_triface@@@std@@@std@@IAEPAUI3D_triface@@PBU3@0PAU3@@Z

// TEMPLATE: GAME 0x564710
// ?_Ufill@?$vector@UI3D_triface@@V?$allocator@UI3D_triface@@@std@@@std@@IAEXPAUI3D_triface@@IABU3@@Z

// TEMPLATE: GAME 0x564820
// ?_Construct@std@@YIXPAUI3D_vertex@@ABU2@@Z

// TEMPLATE: GAME 0x564840
// ?_Construct@std@@YIXPAUI3D_triface@@ABU2@@Z
