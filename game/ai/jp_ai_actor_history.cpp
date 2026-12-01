// What the AI's entities remember of the other characters (PS2 ai_logs, jp_ai_actor_history.cpp; the PC's file is
// most likely the one at 0x4f6a60-0x4f802c, docs/game-files.md, which PS2's ai_logs functions fit in size). The class
// is in jp_ai_entity.h, whose C_entity's member it is. Only a stub so far: GetLog, which ai_fight_manager::Tick calls.

#include "ai/jp_ai_entity.h"

#include "stub.h"

// STUB: GAME 0x4f6ac0
void ai_logs::Init(void *owner)
{
    StubLog("ai_logs::Init");
}

// STUB: GAME 0x4f6b10
void ai_logs::Tick()
{
    StubLog("ai_logs::Tick");
}

// STUB: GAME 0x4f6ea0
void ai_logs::Event(C_actor *act, uint id, void *data)
{
    StubLog("ai_logs::Event");
}

// STUB: GAME 0x4f7780
bool ai_logs::hasLog(C_actor *act, uint *kind)
{
    StubLog("ai_logs::hasLog");
    return false;
}

// STUB: GAME 0x4f77f0
ai_character_log *ai_logs::GetLog(C_actor *act)
{
    StubLog("ai_logs::GetLog");
    return NULL;
}

// STUB: GAME 0x4f7850
ai_character_log *ai_logs::GetMaxAngryCharacter()
{
    StubLog("ai_logs::GetMaxAngryCharacter");
    return NULL;
}

// STUB: GAME 0x4f78e0
ai_character_log *ai_logs::GetMaxFearCharacter()
{
    StubLog("ai_logs::GetMaxFearCharacter");
    return NULL;
}

// STUB: GAME 0x4f7970
ai_character_log *ai_logs::GetMaxDeathCharacter()
{
    StubLog("ai_logs::GetMaxDeathCharacter");
    return NULL;
}

// STUB: GAME 0x4f7a00
ai_character_log *ai_logs::GetMaxOhrozeni()
{
    StubLog("ai_logs::GetMaxOhrozeni");
    return NULL;
}

// STUB: GAME 0x4f7a90
void ai_logs::Destroy(C_actor *act)
{
    StubLog("ai_logs::Destroy");
}

// STUB: GAME 0x4f7b30
void ai_logs::LooseDistant()
{
    StubLog("ai_logs::LooseDistant");
}
