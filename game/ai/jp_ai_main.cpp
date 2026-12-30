// The AI (PS2 jp_ai_main.cpp; the PC's file is most likely the one at 0x538580-0x538c7c, between jp_ai_groups.cpp and
// jp_ai_prislusnici.cpp as the names sort, docs/game-files.md), whose initializer constructs AIManager: the file has
// nothing but AIManager and the compiler-generated functions it brings, its constructor (0x538760) and destructor
// (0x5385c0) and what they and their unwinding call.

#include "ai/jp_ai_main.h"

// PS2 name
// GLOBAL: GAME 0x646c80
ai_manager AIManager;

// The file's initializers by their compiler names, which reccmp pairs only by name: the original's
// .CRT$XCU entries and what they call, in the table's order (tools/enames.py keeps the names current)
// SYNTHETIC: GAME 0x5385a0
// $E16

// SYNTHETIC: GAME 0x00401040
// $E15

// SYNTHETIC: GAME 0x5385b0
// $E15

// SYNTHETIC: GAME 0x538c50
// $E24

// SYNTHETIC: GAME 0x538c70
// $E23

// The parties' out-of-line vector<ai_fight_followship>::insert(iterator, const &), whose growth path the original's
// ai_fight_manager::Tick calls at 0x535ee2 (jp_ai_groups.h's note above 0x536660): taking the member's address forces
// the instantiation our build otherwise inlines at the call site, and its growth path is what emits the helpers
// annotated there -- _Ucopy 0x5370c0, _Ufill 0x537100, std::fill 0x537160, copy_backward 0x5373d0 and size 0x536660.
// The take is inside an external function instead of a file-scope static: a static needs a .CRT$XCU initializer,
// which renumbers the `$CRT_CPP_Initializer` entities the original's table order names. The function is COMDAT and
// unreferenced, so /OPT:REF would drop it (with its reference to the insert); this data pointer's constant
// initializer keeps it without a CRT entry. This TU is linked for AIManager.
typedef std::vector<ai_fight_followship> S_followship_vector;

extern "C" void __cdecl ai_followship_force_536490(S_followship_vector *parties, ai_fight_followship *where,
                                                   const ai_fight_followship *value)
{
    ai_fight_followship *(S_followship_vector::*insert)(ai_fight_followship *, const ai_fight_followship &)
        = &S_followship_vector::insert;
    (parties->*insert)(where, *value);
}

void (__cdecl *g_keep_ai_followship_force_536490)(S_followship_vector *, ai_fight_followship *,
                                                  const ai_fight_followship *) = &ai_followship_force_536490;
