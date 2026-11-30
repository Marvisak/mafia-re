// The saved data's compression (PS2 RamCompress.cpp; the PC's file is most likely the one at 0x559980-0x559ccc,
// docs/game-files.md, between racing.cpp and road_web.cpp as PS2's sorts). A stub so far, for C_car's SaveData and
// LoadData.

#include "RamCompress.h"

#include "stub.h"

// STUB: GAME 0x559980
bool Compress(void *data, uint size, void **out, uint *out_size, bool decompress)
{
    StubLog("Compress %p %p %p", data, out, out_size);
    return false;
}
