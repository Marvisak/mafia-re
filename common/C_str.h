#pragma once

#include <string.h>
#include <types.h>

// The game's reference-counted string (PS2 C_str): the engine's C_string (C_string.h, which the game sees through
// ls3df.h) with the game's members. An empty string has no buffer and converts to the address of its null pointer,
// which reads as "". Insanity3D's C_str (C_str.hpp, later and wider) and H&D Deluxe's C_string (earlier) have the
// same design; the names of the buffer and its members are Insanity3D's.
class C_str {
    // Packed, as H&D Deluxe's C_str_base
#pragma pack(push, 1)
    struct C_rep {
        int ref;
        int size;
        char data[1];

        // FUNCTION: GAME 0x408c50
        C_rep(const char *s, int len) : ref(1), size(len)
        {
            memcpy(data, s, len);
            data[len] = 0;
        }

        // FUNCTION: GAME 0x566780
        C_rep(const char *s1, const char *s2, int len1, int len2) : ref(1), size(len1 + len2)
        {
            memcpy(data, s1, len1);
            memcpy(data + len1, s2, len2);
            data[size] = 0;
        }

        int Size() const
        {
            return size;
        }

        // Takes a reference (H&D Deluxe's name)
        void AddRef()
        {
            ++ref;
        }

        // Frees the buffer through its sized operator delete, inlined but in ClearDirs' copy (PS2 inlines delete[])
        // FUNCTION: GAME 0x403310
        void Release()
        {
            if (!--ref)
                delete this;
        }

        static void *operator new(size_t size, size_t len)
        {
            return new char[size + len];   // a new-expression: the original's null path has its own xor eax, eax
        }

        // FUNCTION: GAME 0x408c90
        static void operator delete(void *p, size_t)
        {
            delete[] (char *)p;
        }
    };
#pragma pack(pop)
    C_rep *rep;

public:
    C_str() : rep(NULL) {}

    C_str(const char *cp)
    {
        if (!cp)
            rep = NULL;
        else {
            int len = strlen(cp);
            rep = new (len) C_rep(cp, len);
        }
    }

    C_str(const C_str &s) : rep(s.rep)
    {
        if (rep)
            rep->AddRef();
    }

    ~C_str()
    {
        if (rep)
            rep->Release();
    }

    // != NULL makes the body big enough that a call nested in an inlined function goes by the budget, as the game's
    // originals have it (the mask in the caches' Match, the folder's path in LoadParticles' Open); rep ? … is inlined
    // there whatever the budget.
    // Behind the destructor, as in H&D Deluxe's C_string: the base blocks' file's copies come in that order.
    operator const char *() const
    {
        return rep != NULL ? rep->data : (const char *)&rep;
    }

    // FUNCTION: GAME 0x5c08b0
    C_str &operator=(const C_str &s)
    {
        if (s.rep)
            s.rep->AddRef();
        if (rep)
            rep->Release();
        rep = s.rep;
        return *this;
    }

    // FUNCTION: GAME 0x4033d0
    C_str &operator=(const char *cp)
    {
        // NULL first, as in Insanity3D: PS2's order (the string's case first, NULL in an else) gives other code
        C_rep *new_rep;
        if (!cp)
            new_rep = NULL;
        else {
            int len = strlen(cp);
            new_rep = new (len) C_rep(cp, len);
        }
        if (rep)
            rep->Release();
        rep = new_rep;
        return *this;
    }

    C_str &operator+=(const char *cp)
    {
        if (!rep)
            return operator=(cp);
        uint len = rep->Size(), len1 = strlen(cp);
        C_rep *new_rep = new (len + len1) C_rep(rep->data, cp, len, len1);
        rep->Release();
        rep = new_rep;
        return *this;
    }

    // FUNCTION: GAME 0x403450
    C_str operator+(const char *cp) const
    {
        if (!rep)
            return cp;
        int len = rep->size, len1 = strlen(cp);
        C_str ret;
        ret.rep = new (len + len1) C_rep(rep->data, cp, len, len1);
        return ret;
    }

#ifdef GAME_EFFECTS_MODEL_NAME
    // Both particle factories check Size() before taking a writable model name.
    // VC6 loads the reference count into a register here, unlike operator[] below.
    char *MutableData()
    {
        const int refs = rep->ref;
        if (refs != 1) {
            C_rep *new_rep = new (rep->Size()) C_rep(rep->data, rep->Size());
            rep->Release();
            rep = new_rep;
        }
        return rep->data;
    }
#endif

    // A character to change: the buffer is made the string's own first, its length read through Size() for new and
    // the copy alike, as H&D's MakeUniqueCopy. Open: OpenBin's copy (past the inline cap) passes rep->size to the copy.
    // FUNCTION: GAME 0x44b170
    char &operator[](int pos)
    {
        if (rep->ref != 1) {
            C_rep *new_rep = new (rep->Size()) C_rep(rep->data, rep->Size());
            rep->Release();
            rep = new_rep;
        }
        return rep->data[pos];
    }

#ifdef GAME_C_STR_SITE_INLINE
    // GAME-only per-TU site copies for C_mission::OpenBin's model-name assignment (Mission.cpp): the original
    // inlines operator[]'s COW clone, the conversion to `const char *` and operator=(const char *) there
    // (0x54211a-0x5421db), while that 4700-instruction body's inline budget leaves all three out of line. Keeping
    // __forceinline on these guarded copies confines the inlining to the sites that call them; the normal members
    // above remain unchanged for every other TU and for LS3DF. The conversion keeps the ternary spelling the inlined
    // site needs (the member's `rep != NULL` form makes its nested calls budget-bound).
    __forceinline char &AtSite(int pos)
    {
        if (rep->ref != 1) {
            C_rep *new_rep = new (rep->size) C_rep(rep->data, rep->size);
            rep->Release();
            rep = new_rep;
        }
        return rep->data[pos];
    }
    __forceinline C_str &AssignSite(const char *cp)
    {
        C_rep *new_rep;
        if (!cp)
            new_rep = NULL;
        else {
            int len = strlen(cp);
            new_rep = new (len) C_rep(cp, len);
        }
        if (rep)
            rep->Release();
        rep = new_rep;
        return *this;
    }
    __forceinline const char *StrSite() const
    {
        return rep ? rep->data : (const char *)&rep;
    }
#endif

    // Unsigned, as Insanity3D's size_t: IGraph::CreateITexture's Size() > 0 is an unsigned compare
    uint Size() const
    {
        return rep ? rep->size : 0;
    }

    // The game's own members, which the caches' DelDir and Open use

    // The same buffer, or the same size and bytes
    bool operator==(const C_str &s) const
    {
        if (rep == s.rep)
            return true;
        if (Size() != s.Size())
            return false;
        return !memcmp(*this, s, Size());
    }

    // A letter's upper case. A member, though it doesn't use the string: its out-of-line copy (0x408ca0) is
    // __thiscall. The name is ours (Insanity3D's Matchi calls tolower). A return in each branch: c += 'A' - 'a' gives
    // sub 0x20 where the original adds -0x20, and a ?: is small enough for VC6 to inline it wherever it is nested in an
    // inlined function, whatever the budget; the original's wasn't (the caches' Open and Create call it out of line in
    // their Match). A local for the result keeps it out of line too, but adds to the pressure in Match's loop, where
    // the out-of-line copy then gives cp2 a register before the conversions' results and takes other registers.
    int ToUpper(int c) const
    {
        if (c >= 'a' && c <= 'z')
            return c + 'A' - 'a';
        return c;
    }

    // The string against a mask: * matches the rest, ? any one character, the others ignore case. An empty string
    // matches only an empty mask. Insanity3D's Match (and its Matchi, which ignores case), the length test not
    // commented out: the end a case of the switch, which tests 0, * and ? in that order. The switch tests a local:
    // the inlined copies (the caches' Create, MakeRelative) keep the character in bl for ToUpper and test a copy in
    // al, which switch (*cp2) merges into one register, and the local spends the budget after which the caches' Create
    // calls C_rep's constructor out of line. The loop left with a break to return !*cp1 after it gives the sound
    // cache's Open another layout of Match's result.
#if defined(GAME_WRECK_CACHE) && defined(_MSC_VER) && _MSC_VER == 1200
    // The mask comparison only reads the strings. In the car's copy VC6 discards the extra unwind state for the mask.
    __declspec(nothrow)
#endif
    // FUNCTION: GAME 0x4035d0
    bool Match(const C_str &s) const
    {
        uint l1 = Size(), l2 = s.Size();
        if (!l1 || !l2)
            return l1 == l2;
        for (const char *cp1 = *this, *cp2 = s; ; ++cp1, ++cp2) {
            char c = *cp2;
            switch (c) {
            case 0:
                return !*cp1;
            case '*':
                return true;
            case '?':
                if (!*cp1)
                    return false;
                break;
            default:
                if (ToUpper(*cp1) != ToUpper(*cp2))
                    return false;
            }
        }
    }
};

// The game's copies, by name: a marker line in the class moves /YX items (a body line from line 128 on weighs
// more). operator+=(const char *) is Mission.cpp's (OpenBin's), the destructor m_cache.cpp's, folded with C_fstr's and
// the frames' map's pair's (named after the copy our linker keeps, foldfix).
// FUNCTION: GAME 0x5454d0
// ??YC_str@@QAEAAV0@PBD@Z

// The buffer's operator new, Mission.cpp's too (OpenBin calls it out of line): it adds its two parameters, the
// buffer's size 9 (packed) and the length. The length is a size_t, so the buffer's operator delete(void *, size_t) is
// both the usual delete (delete this passes the size, 9) and the placement delete the unwinding calls with the length:
// with an int VC6 takes the delete for a placement form only (C2573 on delete this), and new (size_t, int) gets no
// delete for the unwinding (C4291).
// FUNCTION: GAME 0x5454c0
// ??2C_rep@C_str@@SIPAXII@Z

// FUNCTION: GAME 0x4033a0
// ??1C_fstr@@QAE@XZ

// The conversion's first copy is m_cache.cpp's, ToUpper's C_actor.cpp's (the model cache's Open)
// FUNCTION: GAME 0x4033c0
// ??BC_str@@QBEPBDXZ

// FUNCTION: GAME 0x408ca0
// ?ToUpper@C_str@@QBEHH@Z
