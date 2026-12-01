// The AI's check builder (PS2 jp_ai_checkbuild.cpp, PS2's ai_check_builder; the PC's file is most likely the one at
// 0x4f8030-0x4f848c, docs/game-files.md), whose methods the PC's game calls on AIManager (the builder's object at its
// address). Not written yet: the functions the AI's humans call are stubs.

#include "ai/jp_ai_main.h"

#include "stub.h"

// STUB: GAME 0x4f8030
uint ai_manager::TestSpace8RExt(S_vector &pos, float range, float *unknown)
{
    StubLog("ai_manager::TestSpace8RExt");
    return 0;
}

// STUB: GAME 0x4f8330
void ai_manager::RotateVect(S_vector &v, float angle)
{
    StubLog("ai_manager::RotateVect");
}

// STUB: GAME 0x4f8390
uint ai_manager::GetOrientation(S_vector &dir)
{
    StubLog("ai_manager::GetOrientation");
    return 0;
}
