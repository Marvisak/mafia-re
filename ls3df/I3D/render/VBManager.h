#pragma once

#include "I3D/I3d_common.h"

#include <set>
// Only 1.1's buffers use it. 1.2 still includes it: the header takes a number of the file's counter of $E and $S
// names (tools/enames.py), and with it the scene file's static guards have the names that hash to the original's
// places in .bss (tools/bsshash.py), as 1.1's do
#include <list>

// The vertex buffers (PS2 VBManager.cpp), the same design as IBManager.h's index buffers, with buffers per vertex
// format and usage. PS2 names the classes, COMPLETE_VB_STRUCT, VERTEX_FORMAT (ls3df.h) and C_VBManager's functions.
// 1.1's buffers keep their blocks in a std::list and no list of the locked buffers: a buffer stays locked until
// C_VBManager::m_UnlockAllVBuffers unlocks every buffer, always with D3DLOCK_NOSYSLOCK.

// A block of a C_VBuffer, free or given out
struct VBBlock {
    COMPLETE_VB_STRUCT *owner;          // whom it is given out to (cleared when the buffer goes)
    uint index;                         // its first vertex
    uint size;                          // its number of vertices

    VBBlock(COMPLETE_VB_STRUCT *owner1, uint index1, uint size1) : owner(owner1), index(index1), size(size1) {}
};

// The order of a buffer's free blocks: the smallest first
// (the 3.76 engine's name, target/LS3D.dll: a template over the element)
template <class T> struct VBBlock_Less {
    bool operator()(const T &b1, const T &b2) const
    {
        return b1->size < b2->size;
    }
};

// The order of the manager's buffers: the least free space first, as of insertion
template <class T> struct C_VBuffer_Less {
    bool operator()(const T &b1, const T &b2) const;
};

// The vertex buffers (PS2 name). 1.2 declares them before the buffers' class, 1.1 after it (below): the multisets'
// out-of-line functions come in the order of the classes' declarations, the class declared first ahead at each level.
#if ENGINE_VERSION >= 3950
class C_VBManager {
    // A buffer lists itself in locked_buffers while it is locked
    friend class C_VBuffer;
    C_list<C_VBuffer *> locked_buffers;
    std::multiset<C_VBuffer *, C_VBuffer_Less<C_VBuffer *> > buffers;

public:
    C_VBManager();
    ~C_VBManager();
    bool m_Alloc(uint fvf, uint usage, uint stride, uint count, COMPLETE_VB_STRUCT &vb, VERTEX_FORMAT format,
        bool exclusive);
    void m_Free(COMPLETE_VB_STRUCT &vb);
    void m_UnlockAllVBuffers();
    void m_FreeAllUnusedVBuffers(C_VBuffer *buffer);
    void m_FreeAllVBuffers();
    void m_FreeAllVRAMVBuffers();
    void m_DebugStatus2LOG();
    // The locked buffers' count, by reference (the name is a guess): C_VBuffer::m_Lock reads the next index through it
    const int &NumLockedBuffers() const { return locked_buffers.used_size; }
};
#endif

// One vertex buffer, 0x4c bytes (PS2 name; 1.1's 0x40). It stays locked, in C_VBManager's list, until
// C_VBManager::m_UnlockAllVBuffers.
class C_VBuffer {
public:
    uchar *data;                        // the locked buffer, NULL if unlocked
#if ENGINE_VERSION >= 3950
    uint flags;                         // the D3DLOCK_* flags it is locked with
#endif
    uint fvf;                           // D3DFVF_*
    VERTEX_FORMAT vertex_format;
    D3DPOOL pool;
    uint usage;                         // D3DUSAGE_*
    uint stride;                        // the size of a vertex
    IDirect3DVertexBuffer8 *vb;
    std::multiset<VBBlock *, VBBlock_Less<VBBlock *> > free_blocks;
#if ENGINE_VERSION >= 3950
    C_list<VBBlock *> used_blocks;
#else
    std::list<VBBlock *> used_blocks;
#endif
    uint num_vertices;                  // the buffer's size
    uint num_free;                      // the vertices in free blocks
#if ENGINE_VERSION >= 3950
    int lock_index;                     // its place in C_VBManager's list of locked buffers, -1 if unlocked
#endif

    C_VBuffer();
    ~C_VBuffer();
    bool m_Init(uint fvf, uint usage, uint stride, uint count, VERTEX_FORMAT format);
    int m_Alloc(uint count, COMPLETE_VB_STRUCT *owner);
    bool m_Free(uint index);

    // Locks the buffer if it isn't, and returns the vertex's address (names guessed)
    uchar *m_Lock(int index, uint lock_flags);
    void m_Unlock();
};

#if ENGINE_VERSION < 3950
class C_VBManager {
    friend class C_VBuffer;
    std::multiset<C_VBuffer *, C_VBuffer_Less<C_VBuffer *> > buffers;

public:
    C_VBManager();
    ~C_VBManager();
    bool m_Alloc(uint fvf, uint usage, uint stride, uint count, COMPLETE_VB_STRUCT &vb, VERTEX_FORMAT format,
        bool exclusive);
    void m_Free(COMPLETE_VB_STRUCT &vb);
    void m_UnlockAllVBuffers();
    void m_FreeAllUnusedVBuffers(C_VBuffer *buffer);
    void m_FreeAllVBuffers();
    void m_FreeAllVRAMVBuffers();
    void m_DebugStatus2LOG();
};
#endif

template <class T> inline bool C_VBuffer_Less<T>::operator()(const T &b1, const T &b2) const
{
    return b1->num_free < b2->num_free;
}

// PS2 name
extern C_VBManager cVBMan;

// The destructor its initializer's thunk registers, by name (see IBManager.h's)
// SYNTHETIC: LS3DF 0x100688a0
// SYNTHETIC: LS3DF11 0x10065b80
// $E10

#if ENGINE_VERSION >= 3950
// A buffer locked read-only is locked again for writing
// FUNCTION: LS3DF 0x1000af80
inline uchar *C_VBuffer::m_Lock(int index, uint lock_flags)
{
    if (data) {
        if (!(flags & D3DLOCK_READONLY) || lock_flags & D3DLOCK_READONLY)
            return data + stride * index;
        vb->Unlock();
    }
    flags = lock_flags;
    vb->Lock(0, 0, &data, lock_flags);
    if (lock_index < 0) {
        lock_index = cVBMan.NumLockedBuffers();
        cVBMan.locked_buffers.push_back(this);
    }
    return data + stride * index;
}
#else
// 1.1's locks only an unlocked buffer, with the caller's flags (BUFFER_LOCK_FLAGS, I3d_common.h). The locked
// buffer's return and the D3D call reach the pointer through a reference (a guess, like the 1.2 unlock's): where the
// lock is inlined it is one more variable for VC6 to number, and the optimizer's temporaries for it order the face
// groups' copies in the single mesh's and the morph's m_AddFGroups
// FUNCTION: LS3DF11 0x1000ac10
inline uchar *C_VBuffer::m_Lock(int index, uint lock_flags)
{
    uchar *&d = data;
    if (data)
        return d + stride * index;
    vb->Lock(0, 0, &d, lock_flags);
    return data + stride * index;
}
#endif

// Unlocks the buffer if it is locked; 1.2's moves the last locked buffer into its place in the manager's list,
// which it reads through a reference (a guess, like m_Lock's getter: one variable more where it is inlined)
// FUNCTION: LS3DF 0x1000b060
// FUNCTION: LS3DF11 0x1000ac40
inline void C_VBuffer::m_Unlock()
{
    if (data) {
        vb->Unlock();
        data = NULL;
#if ENGINE_VERSION >= 3950
        C_list<C_VBuffer *> &l = cVBMan.locked_buffers;
        l.back()->lock_index = lock_index;
        l.erase(lock_index);
        lock_index = -1;
#endif
    }
}

#if ENGINE_VERSION < 3950
// Inline in 1.1: the scene's destructor and the meshes call C_VBuffer::m_Free themselves
inline void C_VBManager::m_Free(COMPLETE_VB_STRUCT &vb)
{
    if (vb.buffer)
        vb.buffer->m_Free(vb.base);
}
#endif

// The multisets' out-of-line functions (VC6's <xtree>), in the original's order. The destructors follow the
// constructors whose unwinding needs them; the rest comes after VBManager.cpp's functions, the buffer tree's before
// the blocks', interrupted by the header's zero vector's $E (0x10069de0). The copies that don't depend on the tree
// are folded with IBManager.cpp's (IBManager.h).
// TEMPLATE: LS3DF 0x10068a00
// TEMPLATE: LS3DF11 0x10065b90
// ??1?$multiset@PAUVBBlock@@U?$VBBlock_Less@PAUVBBlock@@@@V?$allocator@PAUVBBlock@@@std@@@std@@QAE@XZ

// TEMPLATE: LS3DF 0x100693f0
// TEMPLATE: LS3DF11 0x100665f0
// ??1?$multiset@PAVC_VBuffer@@U?$C_VBuffer_Less@PAVC_VBuffer@@@@V?$allocator@PAVC_VBuffer@@@std@@@std@@QAE@XZ

// TEMPLATE: LS3DF 0x100699d0
// TEMPLATE: LS3DF11 0x100670f0
// ?erase@?$_Tree@PAVC_VBuffer@@PAV1@U_Kfn@?$multiset@PAVC_VBuffer@@U?$C_VBuffer_Less@PAVC_VBuffer@@@@V?$allocator@PAVC_VBuffer@@@std@@@std@@U?$C_VBuffer_Less@PAVC_VBuffer@@@@V?$allocator@PAVC_VBuffer@@@4@@std@@QAE?AViterator@12@V312@@Z

// TEMPLATE: LS3DF 0x10069e00
// TEMPLATE: LS3DF11 0x10067500
// ?erase@?$_Tree@PAVC_VBuffer@@PAV1@U_Kfn@?$multiset@PAVC_VBuffer@@U?$C_VBuffer_Less@PAVC_VBuffer@@@@V?$allocator@PAVC_VBuffer@@@std@@@std@@U?$C_VBuffer_Less@PAVC_VBuffer@@@@V?$allocator@PAVC_VBuffer@@@4@@std@@QAE?AViterator@12@V312@0@Z

// TEMPLATE: LS3DF 0x10069ed0
// TEMPLATE: LS3DF11 0x100675d0
// ?_Inc@const_iterator@?$_Tree@PAVC_VBuffer@@PAV1@U_Kfn@?$multiset@PAVC_VBuffer@@U?$C_VBuffer_Less@PAVC_VBuffer@@@@V?$allocator@PAVC_VBuffer@@@std@@@std@@U?$C_VBuffer_Less@PAVC_VBuffer@@@@V?$allocator@PAVC_VBuffer@@@4@@std@@QAEXXZ

// TEMPLATE: LS3DF 0x10069f20
// ?insert@?$_Tree@PAUVBBlock@@PAU1@U_Kfn@?$multiset@PAUVBBlock@@U?$VBBlock_Less@PAUVBBlock@@@@V?$allocator@PAUVBBlock@@@std@@@std@@U?$VBBlock_Less@PAUVBBlock@@@@V?$allocator@PAUVBBlock@@@4@@std@@QAE?AU?$pair@Viterator@?$_Tree@PAUVBBlock@@PAU1@U_Kfn@a7a840ca

// TEMPLATE: LS3DF 0x1006a160
// TEMPLATE: LS3DF11 0x10066c60
// ?erase@?$_Tree@PAUVBBlock@@PAU1@U_Kfn@?$multiset@PAUVBBlock@@U?$VBBlock_Less@PAUVBBlock@@@@V?$allocator@PAUVBBlock@@@std@@@std@@U?$VBBlock_Less@PAUVBBlock@@@@V?$allocator@PAUVBBlock@@@4@@std@@QAE?AViterator@12@V312@@Z

// TEMPLATE: LS3DF 0x1006a570
// TEMPLATE: LS3DF11 0x10067070
// ?_Inc@const_iterator@?$_Tree@PAUVBBlock@@PAU1@U_Kfn@?$multiset@PAUVBBlock@@U?$VBBlock_Less@PAUVBBlock@@@@V?$allocator@PAUVBBlock@@@std@@@std@@U?$VBBlock_Less@PAUVBBlock@@@@V?$allocator@PAUVBBlock@@@4@@std@@QAEXXZ

// TEMPLATE: LS3DF 0x1006a5c0
// TEMPLATE: LS3DF11 0x100679e0
// ?_Erase@?$_Tree@PAVC_VBuffer@@PAV1@U_Kfn@?$multiset@PAVC_VBuffer@@U?$C_VBuffer_Less@PAVC_VBuffer@@@@V?$allocator@PAVC_VBuffer@@@std@@@std@@U?$C_VBuffer_Less@PAVC_VBuffer@@@@V?$allocator@PAVC_VBuffer@@@4@@std@@IAEXPAU_Node@12@@Z

// TEMPLATE: LS3DF 0x1006a600
// TEMPLATE: LS3DF11 0x10067a20
// ?_Insert@?$_Tree@PAVC_VBuffer@@PAV1@U_Kfn@?$multiset@PAVC_VBuffer@@U?$C_VBuffer_Less@PAVC_VBuffer@@@@V?$allocator@PAVC_VBuffer@@@std@@@std@@U?$C_VBuffer_Less@PAVC_VBuffer@@@@V?$allocator@PAVC_VBuffer@@@4@@std@@IAE?AViterator@12@PAU_Node@12@0ABQAVCf55dff06

// TEMPLATE: LS3DF 0x1006a870
// TEMPLATE: LS3DF11 0x10067c90
// ?_Min@?$_Tree@PAVC_VBuffer@@PAV1@U_Kfn@?$multiset@PAVC_VBuffer@@U?$C_VBuffer_Less@PAVC_VBuffer@@@@V?$allocator@PAVC_VBuffer@@@std@@@std@@U?$C_VBuffer_Less@PAVC_VBuffer@@@@V?$allocator@PAVC_VBuffer@@@4@@std@@KIPAU_Node@12@PAU312@@Z

// TEMPLATE: LS3DF 0x1006a890
// TEMPLATE: LS3DF11 0x10067620
// ?_Erase@?$_Tree@PAUVBBlock@@PAU1@U_Kfn@?$multiset@PAUVBBlock@@U?$VBBlock_Less@PAUVBBlock@@@@V?$allocator@PAUVBBlock@@@std@@@std@@U?$VBBlock_Less@PAUVBBlock@@@@V?$allocator@PAUVBBlock@@@4@@std@@IAEXPAU_Node@12@@Z

// TEMPLATE: LS3DF 0x1006a8d0
// TEMPLATE: LS3DF11 0x100676f0
// ?_Insert@?$_Tree@PAUVBBlock@@PAU1@U_Kfn@?$multiset@PAUVBBlock@@U?$VBBlock_Less@PAUVBBlock@@@@V?$allocator@PAUVBBlock@@@std@@@std@@U?$VBBlock_Less@PAUVBBlock@@@@V?$allocator@PAUVBBlock@@@4@@std@@IAE?AViterator@12@PAU_Node@12@0ABQAUVBBlock@@@Z

// TEMPLATE: LS3DF 0x1006ab40
// ?_Lrotate@?$_Tree@PAUVBBlock@@PAU1@U_Kfn@?$multiset@PAUVBBlock@@U?$VBBlock_Less@PAUVBBlock@@@@V?$allocator@PAUVBBlock@@@std@@@std@@U?$VBBlock_Less@PAUVBBlock@@@@V?$allocator@PAUVBBlock@@@4@@std@@IAEXPAU_Node@12@@Z

// TEMPLATE: LS3DF 0x1006aba0
// TEMPLATE: LS3DF11 0x10067960
// ?_Min@?$_Tree@PAUVBBlock@@PAU1@U_Kfn@?$multiset@PAUVBBlock@@U?$VBBlock_Less@PAUVBBlock@@@@V?$allocator@PAUVBBlock@@@std@@@std@@U?$VBBlock_Less@PAUVBBlock@@@@V?$allocator@PAUVBBlock@@@4@@std@@KIPAU_Node@12@PAU312@@Z

// TEMPLATE: LS3DF 0x1006abc0
// ?_Rrotate@?$_Tree@PAUVBBlock@@PAU1@U_Kfn@?$multiset@PAUVBBlock@@U?$VBBlock_Less@PAUVBBlock@@@@V?$allocator@PAUVBBlock@@@std@@@std@@U?$VBBlock_Less@PAUVBBlock@@@@V?$allocator@PAUVBBlock@@@4@@std@@IAEXPAU_Node@12@@Z

// TEMPLATE: LS3DF 0x1006ac20
// TEMPLATE: LS3DF11 0x10067980
// ??Eiterator@?$_Tree@PAUVBBlock@@PAU1@U_Kfn@?$multiset@PAUVBBlock@@U?$VBBlock_Less@PAUVBBlock@@@@V?$allocator@PAUVBBlock@@@std@@@std@@U?$VBBlock_Less@PAUVBBlock@@@@V?$allocator@PAUVBBlock@@@4@@std@@QAE?AV012@H@Z

// 1.1's buffer tree's operator++(int), out of line where ~C_VBManager calls it
// TEMPLATE: LS3DF11 0x10067cb0
// ??Eiterator@?$_Tree@PAVC_VBuffer@@PAV1@U_Kfn@?$multiset@PAVC_VBuffer@@U?$C_VBuffer_Less@PAVC_VBuffer@@@@V?$allocator@PAVC_VBuffer@@@std@@@std@@U?$C_VBuffer_Less@PAVC_VBuffer@@@@V?$allocator@PAVC_VBuffer@@@4@@std@@QAE?AV012@H@Z

// TEMPLATE: LS3DF 0x1006ac80
// TEMPLATE: LS3DF11 0x10067d70
// ?_Dec@const_iterator@?$_Tree@PAVC_VBuffer@@PAV1@U_Kfn@?$multiset@PAVC_VBuffer@@U?$C_VBuffer_Less@PAVC_VBuffer@@@@V?$allocator@PAVC_VBuffer@@@std@@@std@@U?$C_VBuffer_Less@PAVC_VBuffer@@@@V?$allocator@PAVC_VBuffer@@@4@@std@@QAEXXZ

// TEMPLATE: LS3DF 0x1006ace0
// TEMPLATE: LS3DF11 0x10067d10
// ?_Dec@const_iterator@?$_Tree@PAUVBBlock@@PAU1@U_Kfn@?$multiset@PAUVBBlock@@U?$VBBlock_Less@PAUVBBlock@@@@V?$allocator@PAUVBBlock@@@std@@@std@@U?$VBBlock_Less@PAUVBBlock@@@@V?$allocator@PAUVBBlock@@@4@@std@@QAEXXZ

// The trees' empty node and its reference count, after cVBMan in .bss
// GLOBAL: LS3DF 0x101c5034
// GLOBAL: LS3DF11 0x101c2134
// std::_Tree<VBBlock *,VBBlock *,std::multiset<VBBlock *,VBBlock_Less<VBBlock *>,std::allocator<VBBlock *> >::_Kfn,VBBlock_Less<VBBlock *>,std::allocator<VBBlock *> >::_Nilrefs

// GLOBAL: LS3DF 0x101c5038
// GLOBAL: LS3DF11 0x101c2138
// std::_Tree<VBBlock *,VBBlock *,std::multiset<VBBlock *,VBBlock_Less<VBBlock *>,std::allocator<VBBlock *> >::_Kfn,VBBlock_Less<VBBlock *>,std::allocator<VBBlock *> >::_Nil

// GLOBAL: LS3DF 0x101c503c
// GLOBAL: LS3DF11 0x101c213c
// std::_Tree<C_VBuffer *,C_VBuffer *,std::multiset<C_VBuffer *,C_VBuffer_Less<C_VBuffer *>,std::allocator<C_VBuffer *> >::_Kfn,C_VBuffer_Less<C_VBuffer *>,std::allocator<C_VBuffer *> >::_Nilrefs

// GLOBAL: LS3DF 0x101c5040
// GLOBAL: LS3DF11 0x101c2140
// std::_Tree<C_VBuffer *,C_VBuffer *,std::multiset<C_VBuffer *,C_VBuffer_Less<C_VBuffer *>,std::allocator<C_VBuffer *> >::_Kfn,C_VBuffer_Less<C_VBuffer *>,std::allocator<C_VBuffer *> >::_Nil

// 1.1's: its C_VBuffer constructor is inlined into C_VBManager::m_Alloc, which calls the block tree's _Init, and its
// std::list of blocks has these out of line, folded with IBManager.h's (both lists of pointers)
// TEMPLATE: LS3DF11 0x10067660
// ?_Init@?$_Tree@PAUVBBlock@@PAU1@U_Kfn@?$multiset@PAUVBBlock@@U?$VBBlock_Less@PAUVBBlock@@@@V?$allocator@PAUVBBlock@@@std@@@std@@U?$VBBlock_Less@PAUVBBlock@@@@V?$allocator@PAUVBBlock@@@4@@std@@IAEXXZ

// TEMPLATE: LS3DF11 0x10066ba0
// ??1?$list@PAUVBBlock@@V?$allocator@PAUVBBlock@@@std@@@std@@QAE@XZ

// TEMPLATE: LS3DF11 0x10066bf0
// ?erase@?$list@PAUVBBlock@@V?$allocator@PAUVBBlock@@@std@@@std@@QAE?AViterator@12@V312@@Z

// TEMPLATE: LS3DF11 0x100670c0
// ?_Buynode@?$list@PAUVBBlock@@V?$allocator@PAUVBBlock@@@std@@@std@@IAEPAU_Node@12@PAU312@0@Z
