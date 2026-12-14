#pragma once

#include <string.h>
#include <types.h>

// The engine's reference-counted string, which ls3df.h includes: the 3.76 engine's C_string with its buffer
// C_str_base (target/LS3D.dll's symbols; PS2 has both names, the engine's C_string in the game's cache and game files
// too). The game's own string is C_str (C_str.h), the same design with the game's members. An empty string has no
// buffer and converts to the address of its null pointer, which reads as "". H&D Deluxe's C_string (earlier) and
// Insanity3D's C_str (C_str.hpp, later and wider) have the same design. LS3DF's out-of-line copies the linker kept are
// in IGraph.cpp.
class C_string {
    // Packed, as H&D Deluxe's C_str_base
#pragma pack(push, 1)
    struct C_str_base {
        int ref;
        int size;
        char data[1];

        // FUNCTION: LS3DF 0x1006fe20
        // FUNCTION: LS3DF11 0x1006ceb0
        C_str_base(const void *s, int len) : ref(1), size(len)
        {
            memcpy(data, s, len);
            data[len] = 0;
        }

        // FUNCTION: LS3DF 0x1006fe60
        // FUNCTION: LS3DF11 0x1006cef0
        C_str_base(const char *s1, const char *s2, int len1, int len2) : ref(1), size(len1 + len2)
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

        // FUNCTION: LS3DF 0x1006fec0
        // FUNCTION: LS3DF11 0x1006cf50
        void Release()
        {
            if (!--ref)
                delete this;
        }

        static void *operator new(size_t size, size_t len)
        {
            return new char[size + len];   // a new-expression: the original's null path has its own xor eax, eax
        }

        // The usual delete (delete this passes the size, 9) and the placement delete the unwinding calls with the
        // length (C_str.h)
        // FUNCTION: LS3DF 0x1006fed0
        // FUNCTION: LS3DF11 0x1006cf60
        static void operator delete(void *p, size_t)
        {
            delete[] (char *)p;
        }
    };
#pragma pack(pop)
    C_str_base *rep;

public:
    C_string() : rep(NULL) {}

    C_string(const char *cp)
    {
        if (!cp)
            rep = NULL;
        else {
            int len = strlen(cp);
            rep = new (len) C_str_base(cp, len);
        }
    }

    C_string(const C_string &s) : rep(s.rep)
    {
        if (rep)
            rep->AddRef();
    }

    // FUNCTION: LS3DF 0x1006fee0
    // FUNCTION: LS3DF11 0x1006cf70
    ~C_string()
    {
        if (rep)
            rep->Release();
    }

    // != NULL makes the body big enough that a call nested in an inlined function goes by the budget (C_str.h);
    // LS3DF's WindowProc then matches with the render states' loop written out. Behind the destructor, as in H&D
    // Deluxe's C_string.
    operator const char *() const
    {
        return rep != NULL ? rep->data : (const char *)&rep;
    }

    C_string &operator=(const C_string &s)
    {
        if (s.rep)
            s.rep->AddRef();
        if (rep)
            rep->Release();
        rep = s.rep;
        return *this;
    }

    // FUNCTION: LS3DF 0x1006ff00
    // FUNCTION: LS3DF11 0x1006cf90
    C_string &operator=(const char *cp)
    {
        // NULL first, as in Insanity3D: PS2's order (the string's case first, NULL in an else) gives other code
        C_str_base *new_rep;
        if (!cp)
            new_rep = NULL;
        else {
            int len = strlen(cp);
            new_rep = new (len) C_str_base(cp, len);
        }
        if (rep)
            rep->Release();
        rep = new_rep;
        return *this;
    }

    C_string &operator+=(const char *cp)
    {
        if (!rep)
            return operator=(cp);
        uint len = rep->Size(), len1 = strlen(cp);
        C_str_base *new_rep = new (len + len1) C_str_base(rep->data, cp, len, len1);
        rep->Release();
        rep = new_rep;
        return *this;
    }

    // FUNCTION: LS3DF 0x1006ff80
    // FUNCTION: LS3DF11 0x1006d010
    C_string operator+(const char *cp) const
    {
        if (!rep)
            return cp;
        int len = rep->size, len1 = strlen(cp);
        C_string ret;
        ret.rep = new (len + len1) C_str_base(rep->data, cp, len, len1);
        return ret;
    }

    // A character to change: the buffer is made the string's own first. The length for new is an accessor's value,
    // which the unwinding keeps for the delete (IGraph::CreateITexture); rep->size would be read again there.
    // FUNCTION: LS3DF 0x10070100
    // FUNCTION: LS3DF11 0x1006d190
    char &operator[](int pos)
    {
        if (rep->ref != 1) {
            C_str_base *new_rep = new (rep->Size()) C_str_base(rep->data, rep->size);
            rep->Release();
            rep = new_rep;
        }
        return rep->data[pos];
    }

    // Unsigned, as Insanity3D's size_t: IGraph::CreateITexture's Size() > 0 is an unsigned compare
    uint Size() const
    {
        return rep ? rep->size : 0;
    }
};

// ls3df.h includes this header in the engine's view only. The game's view has the game's own C_str (C_str.h) in its
// place, and the engine's headers it sees name that C_string through a macro: this header's bodies there change
// the game's /YX streams (630 of its functions), a typedef flips near ties in four of its objects, the macro
// neither. A comment line added in ls3df.h moves the engine's (line records).
