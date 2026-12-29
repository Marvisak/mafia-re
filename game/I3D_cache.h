#pragma once

#include "Main.h"
#include "C_fstr.h"

#include <direct.h>
#include <vector>

#include "I3D/I3D.h"
#include "ISound/ISound.h"

// What the caches report a file they couldn't load or open with: the message, the caller's context (PS2's parameters;
// __fastcall under /Gr). The name is ours.
typedef void I3D_CACHE_CB_PROC(const char *msg, void *context);

// The flags Open passes the objects' Open: the errors are reported when the caller has a callback (Insanity3D's name and
// value), and the caches always pass 0x10, Insanity3D's I3DLOAD_BUILD_SECTORS (the PC's engine doesn't
// test it)
#define I3DLOAD_ERRORS 0x4
#define I3DLOAD_BUILD_SECTORS 0x10
// The loaders' message of an error, its text in the first parameter (Insanity3D's name; its value is 1)
#define CBM_ERROR ((LS3D_CALLBACK_MESSAGE)0x10)

// The caller's callback and context, which Open gives the loader for its callback (the name is ours)
struct S_cache_cb_context
{
    I3D_CACHE_CB_PROC *cb;
    void *context;
};

// The objects' reference counts, which Open tests: a cached object nobody else holds can go when the cache is full. The
// frames and the animation sets name it differently, so the template reads it through these (ours).
inline int GetRefCount(const I3D_frame *frm)
{
    return frm->m_RefCount;
}

inline int GetRefCount(const I3D_animation_set *set)
{
    return set->ref;
}

// And a reference more, which Create gives the caller (ours too)
inline void AddRef(I3D_frame *frm)
{
    frm->m_RefCount++;
}

inline void AddRef(I3D_animation_set *set)
{
    set->ref++;
}

// The caches' interface (PS2 C_I3D_cache_base<T>): the vtable of C_I3D_cache<T> but Duplicate, every function pure but
// CreateNew and the destructor. The anim cache's is 0x625dc0, 12 slots.
template<class T>
class C_I3D_cache_base
{
public:
    virtual void SetCacheSize(int size) = 0;
    // Loads a file into the caller's object, which the cache keeps a copy of
    virtual LS3D_RESULT Open(T *obj, const char *name, uint flags, I3D_CACHE_CB_PROC *cb, void *context,
        void *reserved) = 0;
    // The cached object of a name or a new one, loaded from the first folder that has the file
    virtual LS3D_RESULT Create(const char *name, T **obj, I3D_CACHE_CB_PROC *cb, void *context) = 0;
    // A new object for Create (the derived caches ask the engine for one)
    virtual T *CreateNew() const
    {
        return NULL;
    }
    virtual void Clear() = 0;
    virtual ~C_I3D_cache_base() {}
    virtual void AddDir(const char *dir) = 0;
    virtual void DelDir(const char *dir) = 0;
    virtual void ClearDirs() = 0;
    virtual int NumDirs() const = 0;
    virtual const char *GetDir(int index) const = 0;
    // A full path made relative to one of the folders, in place: false if it is in none. PC only (PS2 has ClearUpper
    // in its place), the name is ours.
    virtual bool MakeRelative(char *name) = 0;
};

// The caches of the models, sounds and animations the missions load (PS2 C_I3D_cache<T>, with C_I3D_model_cache,
// C_I3D_sound_cache and C_I3D_anim_cache derived from it; the header's name is ours), 0x28 bytes. Main.cpp has the
// three. Written: the constructor and the destructor, Open, Create, Clear, AddDir and DelDir, and the derived caches'
// CreateNew and Duplicate; the other functions of the vtable are stubs.
template<class T>
class C_I3D_cache : public C_I3D_cache_base<T>
{
public:
    // The derived caches' constructors inline it, storing only their own vtable
    C_I3D_cache() : cache_size(0x100) {}
    // Releases the items (Clear inlined): the derived caches' implicit destructors inline it, and it stores this class's
    // vtable, which only the destructors and its scalar deleting destructor's copy (0x5c1fd0 for the model cache) need
    virtual ~C_I3D_cache()
    {
        Clear();
    }

    // A loaded object and the name it was loaded by (PS2 C_I3D_cache<T>::S_itm; the members' names are ours). The copy
    // constructor assigns the name: the items' _Construct (0x409320) stores the default constructor's NULL first.
    struct S_itm
    {
        T *obj;
        C_str name;
        S_itm() {}
        S_itm(const S_itm &s)
        {
            obj = s.obj;
            name = s.name;
        }
    };

    std::vector<S_itm> items;           // 0x4
    std::vector<C_str> dirs;            // 0x14, the folders AddDir adds, each ending in a backslash
    int cache_size;                     // 0x24, 0x100 (PS2 SetCacheSize)

    virtual void SetCacheSize(int size);
    virtual LS3D_RESULT Open(T *obj, const char *name, uint flags, I3D_CACHE_CB_PROC *cb, void *context,
        void *reserved);
#ifdef GAME_HOLE_MODELS
    LS3D_RESULT OpenHole(T *obj, const char *name, uint flags, I3D_CACHE_CB_PROC *cb, void *context,
        void *reserved);
#endif
    LS3D_RESULT OpenFrame(T *obj, const char *name, uint flags, I3D_CACHE_CB_PROC *cb, void *context,
        void *reserved);
#ifdef GAME_DRIVER_SOUND
    LS3D_RESULT OpenDriverSound(T *obj, const char *name, uint flags, I3D_CACHE_CB_PROC *cb, void *context,
        void *reserved);
#endif
#ifdef GAME_WRECK_CACHE
    LS3D_RESULT OpenWreck(T *obj, const char *name, uint flags, I3D_CACHE_CB_PROC *cb, void *context,
        void *reserved);
#if defined(_MSC_VER) && _MSC_VER == 1200
    // Read the start of the vector by reference so VC6 loads it before forming the temporary name.
    struct S_entries : std::vector<S_itm>
    {
        static S_itm *const &Read(const std::vector<S_itm> &list)
        {
            return list.*(&S_entries::_First);
        }
    };
#endif
    static const char *GetFileName(const C_str &path) { return path; }
#endif
#ifdef GAME_TRAFFIC_TAKEOVER
    // GameInit reuses the cache search index for the directory search in all six model lookups.
    LS3D_RESULT OpenTrafficModel(T *obj, const char *name, uint flags, I3D_CACHE_CB_PROC *cb, void *context,
        void *reserved);
    LS3D_RESULT OpenTrafficDriver(T *obj, const char *name, uint flags, I3D_CACHE_CB_PROC *cb, void *context,
        void *reserved);
#if defined(_MSC_VER) && _MSC_VER == 1200
    // The two driver lookups load the vector end here (0x4b6e3b, 0x4b7794) and again
    // when erasing an entry. Keep VC6 from carrying the first read in EBX.
    struct S_traffic_entries : std::vector<S_itm>
    {
        static uint Size(const std::vector<S_itm> &list)
        {
            const S_itm *first = list.begin();
            S_itm *const volatile &last = list.*(&S_traffic_entries::_Last);
            return first == 0 ? 0 : (uint)(last - first);
        }
    };
#endif
    LS3D_RESULT OpenForTakeover(T *obj, const char *name, uint flags, I3D_CACHE_CB_PROC *cb, void *context,
        void *reserved);
    LS3D_RESULT OpenRaceFallback(T *obj, const char *name, uint flags, I3D_CACHE_CB_PROC *cb, void *context,
        void *reserved);
    void EraseCachedItem(int i)
    {
        items.erase(items.begin() + i);
    }
#endif
    virtual LS3D_RESULT Create(const char *name, T **obj, I3D_CACHE_CB_PROC *cb, void *context);

    // Releases every object, the last loaded first (PS2's, whose names are char arrays it frees here too)
    virtual void Clear()
    {
        for (int i = items.size(); i--;)
            items[i].obj->Release();
        items.clear();
    }

    virtual void AddDir(const char *dir);
    virtual void DelDir(const char *dir);
    virtual void ClearDirs();
    virtual int NumDirs() const;
    virtual const char *GetDir(int index) const;
    virtual bool MakeRelative(char *name);
    // Makes the first object a copy of the second: Open keeps a copy of the object it loaded
    virtual void Duplicate(T *dst, T *src) = 0;

private:
    // The loader's callback: passes the errors on to the caller's (the name is ours)
    static void __stdcall LoadCallback(LS3D_CALLBACK_MESSAGE msg, uint prm1, uint prm2, void *context)
    {
        if (msg == CBM_ERROR) {
            S_cache_cb_context *c = (S_cache_cb_context *)context;
            c->cb((const char *)prm1, c->context);
        }
    }
};

// Adds a folder the cache finds its files in, ending it in a backslash, after removing it if it is there already. The
// name goes through C_fstr, so it is formatted (PS2 copies it with strcpy). The original's three copies are at the end of
// Winstuff.cpp's object, though InitSystem is their only caller (Winstuff.cpp).
template<class T>
void C_I3D_cache<T>::AddDir(const char *dir)
{
    DelDir(dir);
    C_fstr d(dir);
    if (d[(int)d.Size() - 1] != '\\')
        // STRING: GAME 0x636684
        d += "\\";
    dirs.push_back(d);
}

// Removes a folder, the last one added of that name; the name is formatted and ended as AddDir does. The inlined
// erase destroys the string through C_str's scalar deleting destructor (0x5c24f0, with 0), as the original's copies
// do: the string's destructor releases the buffer through the buffer's own operator delete (common/C_str.h), one
// inline call more than a plain delete[], which leaves too little of the budget there to inline the destructor. The
// same chain, nested deeper, leaves ClearDirs calling that operator delete out of line.
template<class T>
void C_I3D_cache<T>::DelDir(const char *dir)
{
    C_fstr d(dir);
    if (d[(int)d.Size() - 1] != '\\')
        d += "\\";
    for (int i = dirs.size(); i--;) {
        if (dirs[i] == d) {
            dirs.erase(dirs.begin() + i);
            break;
        }
    }
}

// The linker folds the three caches' copies of each, but MakeRelative's
template<class T>
void C_I3D_cache<T>::SetCacheSize(int size)
{
    cache_size = size;
}

// Loads a file into the caller's object: a copy of the cached object of that name (the cached names are matched against
// it as masks), or else the file from the first folder that has it, a copy of which the cache then keeps, after
// releasing the first object nobody else holds if the cache is full. An object of the caller's that is in the cache
// leaves it first. Out of memory and a corrupted file end the search, the error unreported.
// The inlined Match calls the mask's conversion and ToUpper out of line, as the originals do, through those functions'
// size (common/C_str.h): VC6 inlines a call nested in an inlined function whatever the budget when the callee is tiny.
// The model cache's copy needs the name read through a local in the match loop (ebp holds it until the temporary is
// built, the index stays in memory) and the flags computed into a local after the callback's context. Most copies
// inlined elsewhere compile alike either way; C_bridge::GameInit, C_game::NewGrenade and LoadDiffData come closer with
// them, C_traffic_car::HulaaaaaMuf and C_railway::GameInit further, whose other differences still move their
// registers (the original builds Match's temporary from a register in some copies and pushes the name first in
// others, which is the code generator's choice of register, not the source's).
// Animation cache eviction uses the out-of-line copy in C_actor.cpp, leaving room for VC6 to inline the
// destruction of the last item. The range erase in Clear still uses the ordinary mutable iterators.
// C_car::CarExplosion omits the unwind state for the Match temporary. LoadParticles in the same file needs it.
// Only the car translation unit tells VC6 Match cannot throw. OpenWreck calls Match directly there, while the
// ordinary cache goes through a member pointer so VC6 keeps the cleanup in the particle loader.
// The errors that end the search are a switch, as Insanity3D's Open has them: the original's copies send both to the
// caller's test of the result, where an if chain lets VC6 thread one of them past it and a return per case both
// (OpenModel, CreateCrashActors, HulaaaaaMuf, CreatePodium, CarExplosion, C_pumper::GameInit, SaveGameLoad).
// Open: no source added to Open fits its callers (((void)0) pads in it): C_opponent::GameInit gets worse from three,
// C_pumper::GameInit from six, the model cache's own copy from ten, OpenModel from twelve, and C_racing::CreatePodium
// gains only from thirteen. So the callers' gaps are their own: CreateCrashActors' was its scene call, the scene's
// inline SetFrameSector. HulaaaaaMuf's own budget is off before Open (an S_vector constructed out of line).
// Insanity3D's Open has two asserts (the cached item isn't the caller's object, the new one exists), H&D's one (the
// new one); the game is built with NDEBUG, so they would compile out. Not it: Insanity3D's success block and
// aggregate context, the unused parameter ((void)reserved moves other decisions), a default case, casts, the match
// loop's and flags' locals. CarExplosion's difference isn't the budget.
#include "I3D_cache_open.h"
#ifdef GAME_WRECK_CACHE
#define GAME_CACHE_WRECK
#include "I3D_cache_open.h"
#undef GAME_CACHE_WRECK
#endif
#define GAME_CACHE_DIRECT_REF
#include "I3D_cache_open.h"
#undef GAME_CACHE_DIRECT_REF
#ifdef GAME_HOLE_MODELS
#define GAME_CACHE_HOLE
#define GAME_CACHE_SHARE_INDEX
#include "I3D_cache_open.h"
#undef GAME_CACHE_SHARE_INDEX
#undef GAME_CACHE_HOLE
#endif
#ifdef GAME_DRIVER_SOUND
#define GAME_CACHE_DRIVER_SOUND
#include "I3D_cache_open.h"
#undef GAME_CACHE_DRIVER_SOUND
#endif
#ifdef GAME_TRAFFIC_TAKEOVER
#define GAME_CACHE_SHARE_INDEX
#define GAME_CACHE_TRAFFIC_MODEL
#include "I3D_cache_open.h"
#undef GAME_CACHE_TRAFFIC_MODEL
#define GAME_CACHE_TRAFFIC_DRIVER
#include "I3D_cache_open.h"
#undef GAME_CACHE_TRAFFIC_DRIVER
#undef GAME_CACHE_SHARE_INDEX
#define GAME_CACHE_ERASE_CALL
#include "I3D_cache_open.h"
#undef GAME_CACHE_ERASE_CALL
#define GAME_CACHE_RACE_FALLBACK
#include "I3D_cache_open.h"
#undef GAME_CACHE_RACE_FALLBACK
#endif

// The cached object of a name, or a new one loaded from the first folder that has the file, which the cache then keeps
// (after releasing the first object nobody else holds if the cache is full): a reference for the caller either way.
// Out of memory and a corrupted file end the search; NULL on failure, which the caller's callback is told of. C_game::Init
// inlines the anim cache's (its EH states show the message's temporary, though Init passes no callback). Without an
// object from CreateNew it returns 0, as the original's do.
template<class T>
LS3D_RESULT C_I3D_cache<T>::Create(const char *name, T **obj, I3D_CACHE_CB_PROC *cb, void *context)
{
    *obj = NULL;
    for (uint i = 0; i < items.size(); i++) {
        if (!items[i].name.Match(name))
            continue;
        AddRef(items[i].obj);
        *obj = items[i].obj;
        return I3D_OK;
    }
    LS3D_RESULT ret = I3DERR_NOFILE;
    T *o = CreateNew();
    if (!o)
        return I3D_OK;
    S_cache_cb_context c;
    c.cb = cb;
    c.context = context;
    for (uint k = 0; k < dirs.size(); k++) {
        ret = o->Open(dirs[k] + name, cb ? I3DLOAD_ERRORS : 0, LoadCallback, &c);
        if (ret == I3DERR_NOFILE)
            continue;
        if (ret == I3DERR_OUTOFMEM || ret == I3DERR_FILECORRUPTED) {
            o->Release();
            return ret;
        }
        if (ret < I3D_OK)
            continue;
        if (items.size() >= (uint)cache_size) {
            for (uint m = 0; m < items.size(); m++) {
                if (GetRefCount(items[m].obj) == 1) {
                    items[m].obj->Release();
                    items.erase(items.begin() + m);
                    break;
                }
            }
        }
        items.push_back(S_itm());
        items.back().obj = o;
        items.back().name = name;
        AddRef(o);
        *obj = o;
        return ret;
    }
    o->Release();
    if (cb)
        // STRING: GAME 0x63229c
        cb(C_fstr("Failed to load file: %s", name), context);
    return ret;
}

template<class T>
void C_I3D_cache<T>::ClearDirs()
{
    dirs.clear();
}

template<class T>
int C_I3D_cache<T>::NumDirs() const
{
    return dirs.size();
}

template<class T>
const char *C_I3D_cache<T>::GetDir(int index) const
{
    return dirs[index];
}

// A full path made relative to the folders, in place: cut to the part after the current folder if it is under it, then
// for the first of the folders it is under, the rest after that folder is copied over the name; false if it is in none
// (the name unchanged). Both are matched as masks (C_str::Match).
// The found path's s[] is called out of line, and the loop's and the end's destructors inline the buffer's release.
// Open: the sound and anim caches' copies give two of the code generator's temporaries other registers than the
// original's: C_rep's constructor's data argument goes through edx where the original uses ecx, operator new's size
// through eax where it uses edx. The source doesn't choose those registers; the model cache's copy has the
// original's.
template<class T>
bool C_I3D_cache<T>::MakeRelative(char *name)
{
    char dir[MAX_PATH];
    _getcwd(dir, MAX_PATH);
    // STRING: GAME 0x637f58
    C_fstr mask("%s\\*", dir);
    C_str s(name);
    if (s.Match(mask))
        s = &s[(int)mask.Size() - 1];
    for (uint i = 0; i < dirs.size(); i++) {
        // STRING: GAME 0x6323b4
        C_str d = dirs[i] + "*";
        if (s.Match(d)) {
            strcpy(name, &s[(int)dirs[i].Size()]);
            return true;
        }
    }
    return false;
}

// VTABLE: GAME 0x625cf4
class C_I3D_model_cache : public C_I3D_cache<I3D_model>
{
public:
    // The model's hierarchy, without the frames' user data (the game's actors)
    // FUNCTION: GAME 0x5c23a0
    virtual void Duplicate(I3D_model *dst, I3D_model *src)
    {
        dst->DuplicateHierarchy(src);
        dst->EnumFrames(cbClearData, 0, ENUMF_ALL, NULL);
    }

    // FUNCTION: GAME 0x5c23d0
    static I3DENUMRET __stdcall cbClearData(I3D_frame *frm, uint context)
    {
        frm->m_UserData = 0;
        return I3DENUMRET_OK;
    }

    // FUNCTION: GAME 0x5c23e0
    virtual I3D_model *CreateNew() const
    {
        return (I3D_model *)driver->CreateFrame(FRAME_MODEL);
    }
};

// VTABLE: GAME 0x625d8c
class C_I3D_sound_cache : public C_I3D_cache<I3D_sound>
{
public:
#ifdef GAME_CACHE_DERIVED_DTORS
    virtual ~C_I3D_sound_cache() {}
#endif
    // The source's file opened again, with its flags
    // FUNCTION: GAME 0x5c23f0
    virtual void Duplicate(I3D_sound *dst, I3D_sound *src)
    {
        // STRING: GAME 0x63d2a0
        dst->Open(src->GetSoundSource() ? src->GetSoundSource()->GetFileName() : "", src->GetOpenFlags(), NULL, NULL);
    }

    // FUNCTION: GAME 0x5c2430
    virtual I3D_sound *CreateNew() const
    {
        return (I3D_sound *)driver->CreateFrame(FRAME_SOUND);
    }
};

// The source's file name, which the sound cache's Duplicate calls out of line (the engine's inline, ISound/ISound.h)
// FUNCTION: GAME 0x4ef480
// ?GetFileName@ISND_source@@QBEPBDXZ

// VTABLE: GAME 0x625e24
class C_I3D_anim_cache : public C_I3D_cache<I3D_animation_set>
{
public:
#ifdef GAME_CACHE_DERIVED_DTORS
    virtual ~C_I3D_anim_cache() {}
#endif
    // FUNCTION: GAME 0x5c2440
    virtual I3D_animation_set *CreateNew() const
    {
        return driver->CreateAnimationSet();
    }

    // Nothing to copy: the original's is an empty ret 8, folded with the other empty functions of its kind (0x4d2040)
    virtual void Duplicate(I3D_animation_set *dst, I3D_animation_set *src) {}
};

extern C_I3D_model_cache model_cache;
extern C_I3D_sound_cache sound_cache;
extern C_I3D_anim_cache anim_cache;

#if defined(_MSC_VER) && _MSC_VER == 1200
// Use a const input range for single-item eviction so its copy can be
// instantiated separately from the range erase used by Clear.
typedef C_I3D_cache<I3D_animation_set>::S_itm AnimationCacheItem;
namespace std {
#if defined(GAME_ANIMATION_CACHE_EXTERN_COPY)
extern template AnimationCacheItem *copy(const AnimationCacheItem *, const AnimationCacheItem *, AnimationCacheItem *);
#endif

template<> inline AnimationCacheItem *vector<AnimationCacheItem>::erase(AnimationCacheItem *where)
{
    std::copy(static_cast<const AnimationCacheItem *>(where + 1), static_cast<const AnimationCacheItem *>(end()),
        where);
    _Destroy(_Last - 1, _Last);
    --_Last;
    return where;
}
}
#endif

// The items' helpers, which CloseSystem's inlined Clear calls. The linker folded the three caches' copies of each; the
// original kept the first file's (Main.cpp's for the assignment).
// SYNTHETIC: GAME 0x5c2540
// ??4S_itm@?$C_I3D_cache@VI3D_animation_set@@@@QAEAAU01@ABU01@@Z

// SYNTHETIC: GAME 0x410c30
// ??1S_itm@?$C_I3D_cache@VI3D_animation_set@@@@QAE@XZ

// The scalar deleting destructor through which the anim cache's Create and Open destroy the erased items (with 0; see
// Open's comment): C_animations.cpp's copy
// SYNTHETIC: GAME 0x4118e0
// ??_GS_itm@?$C_I3D_cache@VI3D_animation_set@@@@QAEPAXI@Z

// TEMPLATE: GAME 0x409230
// ?_Destroy@?$vector@US_itm@?$C_I3D_cache@VI3D_animation_set@@@@V?$allocator@US_itm@?$C_I3D_cache@VI3D_animation_set@@@@@std@@@std@@IAEXPAUS_itm@?$C_I3D_cache@VI3D_animation_set@@@@0@Z

// TEMPLATE: GAME 0x409260
// ?copy@std@@YIPAUS_itm@?$C_I3D_cache@VI3D_animation_set@@@@PAU23@00@Z

// The items' insert's helpers, C_actor.cpp's copies too: copy_backward and the copy constructor's _Construct
// TEMPLATE: GAME 0x4092c0
// ?copy_backward@std@@YIPAUS_itm@?$C_I3D_cache@VI3D_animation_set@@@@PAU23@00@Z

// TEMPLATE: GAME 0x409320
// ?_Construct@std@@YIXPAUS_itm@?$C_I3D_cache@VI3D_sound@@@@ABU23@@Z

// The items' erase, which C_mission::UnInit's inlined Clear calls out of line (CloseSystem's inlines it); the original
// kept Mission.cpp's copy.
// TEMPLATE: GAME 0x548330
// std::vector<C_I3D_cache<I3D_animation_set>::S_itm,std::allocator<C_I3D_cache<I3D_animation_set>::S_itm> >::erase

// The items' clear, which C_mission::Close's inlined Clear calls out of line, its erase inlined (Mission.cpp's copy,
// the three caches' folded)
// TEMPLATE: GAME 0x547230
// std::vector<C_I3D_cache<I3D_animation_set>::S_itm,std::allocator<C_I3D_cache<I3D_animation_set>::S_itm> >::clear

// The folders' insert, which AddDir's inlined push_back calls, and its helper
// TEMPLATE: GAME 0x566c60
// ?insert@?$vector@VC_str@@V?$allocator@VC_str@@@std@@@std@@QAEXPAVC_str@@IABV3@@Z

// TEMPLATE: GAME 0x566f00
// ?_Construct@std@@YIXPAVC_str@@ABV2@@Z

// The folders' scalar deleting destructor, through which the three caches' DelDir destroy the erased folder (with 0;
// see DelDir's comment): Main.cpp's copy
// SYNTHETIC: GAME 0x5c24f0
// ??_GC_str@@QAEPAXI@Z

// TEMPLATE: GAME 0x5665a0
// C_I3D_cache<I3D_model>::AddDir

// TEMPLATE: GAME 0x5667e0
// C_I3D_cache<I3D_sound>::AddDir

// TEMPLATE: GAME 0x566990
// C_I3D_cache<I3D_animation_set>::AddDir

// TEMPLATE: GAME 0x5c06a0
// C_I3D_cache<I3D_model>::DelDir

// TEMPLATE: GAME 0x5c10e0
// C_I3D_cache<I3D_sound>::DelDir

// TEMPLATE: GAME 0x5c1aa0
// C_I3D_cache<I3D_animation_set>::DelDir

// The three caches' Open, which differ in what they inline; LoadParticles inlines the model cache's (vehicles/C_car.cpp)
// TEMPLATE: GAME 0x4087e0
// C_I3D_cache<I3D_model>::Open

// TEMPLATE: GAME 0x408d90
// C_I3D_cache<I3D_sound>::Open

// TEMPLATE: GAME 0x5c1670
// C_I3D_cache<I3D_animation_set>::Open

// The loader's callback, the three caches' folded into one
// TEMPLATE: GAME 0x410c50
// ?LoadCallback@?$C_I3D_cache@VI3D_model@@@@CGXW4LS3D_CALLBACK_MESSAGE@@IIPAX@Z

// The model cache's items' helpers that LoadParticles' inlined Open calls (vehicles/C_car.cpp), folded with the other
// caches': the default constructor, size, erase of one item and push_back's insert(P, x)
// SYNTHETIC: GAME 0x403730
// ??0S_itm@?$C_I3D_cache@VI3D_sound@@@@QAE@XZ

// TEMPLATE: GAME 0x47bbb0
// ?size@?$vector@US_itm@?$C_I3D_cache@VI3D_model@@@@V?$allocator@US_itm@?$C_I3D_cache@VI3D_model@@@@@std@@@std@@QBEIXZ

// TEMPLATE: GAME 0x481890
// ?erase@?$vector@US_itm@?$C_I3D_cache@VI3D_model@@@@V?$allocator@US_itm@?$C_I3D_cache@VI3D_model@@@@@std@@@std@@QAEPAUS_itm@?$C_I3D_cache@VI3D_model@@@@PAU34@@Z

// TEMPLATE: GAME 0x410e80
// ?insert@?$vector@US_itm@?$C_I3D_cache@VI3D_animation_set@@@@V?$allocator@US_itm@?$C_I3D_cache@VI3D_animation_set@@@@@std@@@std@@QAEPAUS_itm@?$C_I3D_cache@VI3D_animation_set@@@@PAU34@ABU34@@Z

// The items' vector's _Ufill, which its insert calls; the original's first copy is C_animations.cpp's
// TEMPLATE: GAME 0x4110f0
// ?_Ufill@?$vector@US_itm@?$C_I3D_cache@VI3D_sound@@@@V?$allocator@US_itm@?$C_I3D_cache@VI3D_sound@@@@@std@@@std@@IAEXPAUS_itm@?$C_I3D_cache@VI3D_sound@@@@IABU34@@Z

// The caches' Create, each its own, and Clear, the three's folded
// TEMPLATE: GAME 0x5c0290
// ?Create@?$C_I3D_cache@VI3D_model@@@@UAE?AW4LS3D_RESULT@@PBDPAPAVI3D_model@@P6IX0PAX@Z2@Z

// TEMPLATE: GAME 0x5c0c40
// ?Create@?$C_I3D_cache@VI3D_sound@@@@UAE?AW4LS3D_RESULT@@PBDPAPAVI3D_sound@@P6IX0PAX@Z2@Z

// TEMPLATE: GAME 0x4104f0
// ?Create@?$C_I3D_cache@VI3D_animation_set@@@@UAE?AW4LS3D_RESULT@@PBDPAPAVI3D_animation_set@@P6IX0PAX@Z2@Z

// TEMPLATE: GAME 0x5c1050
// ?Clear@?$C_I3D_cache@VI3D_model@@@@UAEXXZ

// The folders' functions, the three caches' folded but MakeRelative's
// TEMPLATE: GAME 0x5c08f0
// ?NumDirs@?$C_I3D_cache@VI3D_model@@@@UBEHXZ

// TEMPLATE: GAME 0x5c0910
// ?GetDir@?$C_I3D_cache@VI3D_model@@@@UBEPBDH@Z

// TEMPLATE: GAME 0x5c12f0
// ?ClearDirs@?$C_I3D_cache@VI3D_model@@@@UAEXXZ

// TEMPLATE: GAME 0x5c1660
// ?SetCacheSize@?$C_I3D_cache@VI3D_model@@@@UAEXH@Z

// TEMPLATE: GAME 0x5c0930
// ?MakeRelative@?$C_I3D_cache@VI3D_model@@@@UAE_NPAD@Z

// TEMPLATE: GAME 0x5c1360
// ?MakeRelative@?$C_I3D_cache@VI3D_sound@@@@UAE_NPAD@Z

// TEMPLATE: GAME 0x5c1cb0
// ?MakeRelative@?$C_I3D_cache@VI3D_animation_set@@@@UAE_NPAD@Z

// The abstract base's destructors, which the caches' destructors' unwinding calls
// SYNTHETIC: GAME 0x5c0c30
// ??1?$C_I3D_cache_base@VI3D_model@@@@UAE@XZ

// SYNTHETIC: GAME 0x5c1650
// ??1?$C_I3D_cache_base@VI3D_sound@@@@UAE@XZ

// SYNTHETIC: GAME 0x5c1fa0
// ??1?$C_I3D_cache_base@VI3D_animation_set@@@@UAE@XZ

// And the vectors' destructors (the items', the three caches' folded)
// TEMPLATE: GAME 0x5c2450
// ??1?$vector@VC_str@@V?$allocator@VC_str@@@std@@@std@@QAE@XZ

// TEMPLATE: GAME 0x5c24b0
// ??1?$vector@US_itm@?$C_I3D_cache@VI3D_model@@@@V?$allocator@US_itm@?$C_I3D_cache@VI3D_model@@@@@std@@@std@@QAE@XZ

// The abstract base's vtables, which the caches' constructors store first, and its scalar deleting destructors
// VTABLE: GAME 0x625c90
// class C_I3D_cache_base<I3D_model>

// VTABLE: GAME 0x625d28
// class C_I3D_cache_base<I3D_sound>

// VTABLE: GAME 0x625dc0
// class C_I3D_cache_base<I3D_animation_set>

// SYNTHETIC: GAME 0x5c20e0
// ??_G?$C_I3D_cache_base@VI3D_model@@@@UAEPAXI@Z

// SYNTHETIC: GAME 0x5c2230
// ??_G?$C_I3D_cache_base@VI3D_sound@@@@UAEPAXI@Z

// SYNTHETIC: GAME 0x5c2380
// ??_E?$C_I3D_cache_base@VI3D_animation_set@@@@UAEPAXI@Z

// The caches' scalar deleting destructors
// SYNTHETIC: GAME 0x5bd0c0
// ??_EC_I3D_model_cache@@UAEPAXI@Z

// SYNTHETIC: GAME 0x5bd270
// ??_EC_I3D_sound_cache@@UAEPAXI@Z

// SYNTHETIC: GAME 0x5bd420
// ??_GC_I3D_anim_cache@@UAEPAXI@Z

// The caches' own vtables, which their destructors store, the scalar deleting destructors those point to, and the
// copies of the destructor they call
// VTABLE: GAME 0x625cc0
// class C_I3D_cache<I3D_model>

// VTABLE: GAME 0x625d58
// class C_I3D_cache<I3D_sound>

// VTABLE: GAME 0x625df0
// class C_I3D_cache<I3D_animation_set>

// SYNTHETIC: GAME 0x5c1fb0
// ??_E?$C_I3D_cache@VI3D_model@@@@UAEPAXI@Z

// SYNTHETIC: GAME 0x5c2100
// ??_G?$C_I3D_cache@VI3D_sound@@@@UAEPAXI@Z

// SYNTHETIC: GAME 0x5c2250
// ??_E?$C_I3D_cache@VI3D_animation_set@@@@UAEPAXI@Z

// TEMPLATE: GAME 0x5c1fd0
// ??1?$C_I3D_cache@VI3D_model@@@@UAE@XZ

// TEMPLATE: GAME 0x5c2120
// ??1?$C_I3D_cache@VI3D_sound@@@@UAE@XZ

// TEMPLATE: GAME 0x5c2270
// ??1?$C_I3D_cache@VI3D_animation_set@@@@UAE@XZ

// The caches' implicit constructors, which the globals' initializers call (Main.cpp)
// SYNTHETIC: GAME 0x5bd080
// ??0C_I3D_model_cache@@QAE@XZ

// SYNTHETIC: GAME 0x5bd230
// ??0C_I3D_sound_cache@@QAE@XZ

// SYNTHETIC: GAME 0x5bd3e0
// ??0C_I3D_anim_cache@@QAE@XZ

// The caches' implicit destructors, which inline it
// SYNTHETIC: GAME 0x5bcf60
// ??1C_I3D_model_cache@@UAE@XZ

// SYNTHETIC: GAME 0x5bd120
// ??1C_I3D_sound_cache@@UAE@XZ

// SYNTHETIC: GAME 0x5bd2d0
// ??1C_I3D_anim_cache@@UAE@XZ
