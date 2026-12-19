// The import library LS3DF 1.1 and 1.2 were linked with: a later rw_data.dll's, with 18 exports where the game's DLL
// has 12. An import's hint is the position of its name among the DLL's sorted exports, and the hints of the engine's
// eight imports are 3 (dtaClose), 6 (dtaDelete), 9 (dtaGetTime), 10 (dtaOpen), 12 (dtaOpenWrite), 13 (dtaRead), 14
// (dtaSeek) and 17 (dtaWrite), where the game's DLL gives 1, 3, 5, 6, 7, 8, 9 and 11, the hints Game.exe and 1.0's
// engine have. So six more names sorted among the twelve: two before dtaClose, and one each between dtaClose and
// dtaDelete, dtaDelete and dtaGetTime, dtaOpen and dtaOpenWrite, dtaSeek and dtaWrite. What they were isn't known:
// the six stubs named "unknown" only sort where a name has to. LINK makes the library from these stubs.
//
// The engine V3.93.2 (2003-01-22) was linked with an earlier library: its dtaWrite has hint 16, its seven other imports
// 1.1's hints, so that DLL lacked one of the two names between dtaSeek and dtaWrite. dtaSetDtaFirstForce is the game's
// DLL's, of July 2002, so the missing one was most likely the unknown one (ENGINE_VERSION 3932: rw_data_engine_3_93_2).
// rw_data.dll itself shipped unchanged with every one of these engines.

#define STUB0(name) __declspec(dllexport) void __stdcall name(void) {}
#define STUB1(name) __declspec(dllexport) void __stdcall name(int a1) {}
#define STUB2(name) __declspec(dllexport) void __stdcall name(int a1, int a2) {}
#define STUB3(name) __declspec(dllexport) void __stdcall name(int a1, int a2, int a3) {}

STUB0(dtaAunknown)
STUB2(dtaBin2Text)
STUB0(dtaBunknown)
STUB1(dtaClose)
STUB1(dtaCreate)
STUB0(dtaCunknown)
STUB1(dtaDelete)
STUB1(dtaDumpMemoryLeaks)
STUB0(dtaEunknown)
STUB3(dtaGetTime)
STUB2(dtaOpen)
STUB0(dtaOpenUnknown)
STUB2(dtaOpenWrite)
STUB3(dtaRead)
STUB3(dtaSeek)
STUB0(dtaSetDtaFirstForce)
#if !defined(ENGINE_VERSION) || ENGINE_VERSION >= 3934
STUB0(dtaTunknown)
#endif
STUB3(dtaWrite)
