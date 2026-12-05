#pragma once

#include "actors/C_human.h"

// The humans' movement towards a place (PS2's C_movement.cpp; the PC's file is the one at 0x446030-0x446f1c,
// docs/game-files.md), which the AI's entities use: free functions, __fastcall under /Gr (the human in ecx, the place
// in edx). PS2 names; the parameters' names are ours.

// Turns the human to look at pos within the time, true while it still turns: stepping round, or faster; a large turn on
// the spot unless no_turn
bool HumanLookTo(C_human *human, const S_vector &pos, uint time, bool step, bool no_turn);
// Walks the human to pos, true while it is on its way
bool HumanMoveTo(C_human *human, S_vector &pos, uint time, bool run, uint run_limit, bool snap, bool straight);
