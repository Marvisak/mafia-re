// Most likely PS2's jp_ai_checkpoints.cpp (file 52 at 0x4f8490-0x5053fc, docs/game-files.md), between
// jp_ai_actor_history.cpp and jp_ai_entity.cpp as the names sort: ai_wayfind's methods and ai_path's (PS2's other
// classes of the AI's paths). Nothing written yet: the functions C_human.cpp calls are stubs.

#include "ai/jp_ai_main.h"

#include "stub.h"

// STUB: GAME 0x4f9be0
ai_path *ai_wayfind::GetOptimalPath()
{
    StubLog("ai_wayfind::GetOptimalPath");
    return NULL;
}

// STUB: GAME 0x4fbae0
void ai_wayfind::GetPosition(S_vector &pos, uint *node, uint *found, uint mode)
{
    StubLog("ai_wayfind::GetPosition");
}

// STUB: GAME 0x4fbb20
bool ai_wayfind::FindWaySHORTEST(S_vector &from, S_vector &to, uint mode, bool unknown)
{
    StubLog("ai_wayfind::FindWaySHORTEST");
    return false;
}

// STUB: GAME 0x4fbd50
bool ai_wayfind::FindWayCORNERNEAR(S_vector &from, S_vector &to, uint mode, ai_corner_hide_info *info,
    bool unknown)
{
    StubLog("ai_wayfind::FindWayCORNERNEAR");
    return false;
}

// STUB: GAME 0x4fc260
bool ai_wayfind::FindWayRUNAWAY_V1(S_vector &from, S_vector &to, float dist, uint mode, bool unknown)
{
    StubLog("ai_wayfind::FindWayRUNAWAY_V1");
    return false;
}

// STUB: GAME 0x4fc640
bool ai_wayfind::FindWayFORWARD_V2(S_vector &from, S_vector &to, float unknown, uint mode, bool unknown2)
{
    StubLog("ai_wayfind::FindWayFORWARD_V2");
    return false;
}

// STUB: GAME 0x4fcaf0
bool ai_wayfind::FindWayFORWARD_V3(S_vector &from, S_vector &to, C_human *human, C_human *target,
    float unknown, uint mode, bool unknown2)
{
    StubLog("ai_wayfind::FindWayFORWARD_V3");
    return false;
}

// STUB: GAME 0x4fcfd0
bool ai_wayfind::FindWaySEARCH(ai_check_search *search, uint unknown, uint mode, bool unknown2)
{
    StubLog("ai_wayfind::FindWaySEARCH");
    return false;
}

// STUB: GAME 0x4fd330
bool ai_wayfind::hasCornerVisHide(ai_seg_corner *corner, S_vector &target, S_vector &pos, S_vector &dir,
    uint *sides, bool crouched, float range)
{
    StubLog("ai_wayfind::hasCornerVisHide");
    return false;
}

// STUB: GAME 0x4fd630
void ai_path::Destroy()
{
    StubLog("ai_path::Destroy");
}

// STUB: GAME 0x5010a0
int ai_path::UpdateSpec(S_vector pos, bool unknown, C_actor *act)
{
    StubLog("ai_path::UpdateSpec");
    return 0;
}

// STUB: GAME 0x5019d0
void ai_path::GetNextNormalWaypoint(const S_vector &pos, bool unknown)
{
    StubLog("ai_path::GetNextNormalWaypoint");
}

// STUB: GAME 0x501c60
void ai_path::GetNormalWaypoint(const S_vector &pos)
{
    StubLog("ai_path::GetNormalWaypoint");
}

// STUB: GAME 0x501ef0
void ai_path::GetNextSpecWaypoint(const S_vector &pos)
{
    StubLog("ai_path::GetNextSpecWaypoint");
}

// STUB: GAME 0x501f90
bool ai_path::isLastNormalWaypoint()
{
    StubLog("ai_path::isLastNormalWaypoint");
    return false;
}

// STUB: GAME 0x501ff0
bool ai_path::isInConnection(const S_vector &a, const S_vector &b, const S_vector &pos, float width_a, float width_b)
{
    StubLog("ai_path::isInConnection");
    return false;
}

// STUB: GAME 0x5026c0
void ai_path::Tick(uint time, C_human *human, bool run, bool unknown)
{
    StubLog("ai_path::Tick");
}

// STUB: GAME 0x5029f0
void ai_path::Update(C_actor *act)
{
    StubLog("ai_path::Update");
}

// STUB: GAME 0x503010
bool ai_path::GetDestination(S_vector &pos)
{
    StubLog("ai_path::GetDestination");
    return false;
}

// STUB: GAME 0x503060
void ai_path::DelayTest()
{
    StubLog("ai_path::DelayTest");
}

// STUB: GAME 0x503230
bool ai_wayfind::FindCORNERNEAR(S_vector &from, S_vector &to, ai_corner_hide_info *info)
{
    StubLog("ai_wayfind::FindCORNERNEAR");
    return false;
}
