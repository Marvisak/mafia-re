// The index buffers (PS2 IBManager.cpp, __FILE__ C:\MyProjects\engine8\I3D\IBManager.cpp), at 0x1005aad0-0x1005c760
// in the original, then the multisets' out-of-line functions up to 0x1005d010. PS2 has C_IBuffer's constructor,
// destructor and m_Init and C_IBManager's functions; the PC's C_IBuffer also shares its buffer out (m_Alloc, m_Free).
// The header's zero vector (0x101b50ec) has its $E at 0x1005c740, among the multisets' functions: the standard headers
// come first, windows.h whole (see tools/autopch.py). 1.1's $E comes later, between the block tree's _Insert and
// _Min: its file had more in front, which <vector> gives exactly (<queue> or <limits> would too; which it was isn't
// known, 1.1's buffers being the ones that use the standard containers).
#include <windows.h>
#include <set>
#include <list>
#if defined(ENGINE_VERSION) && ENGINE_VERSION < 3950  // 1.1 (ls3df.h, included below, sets 1.2's default)
#include <vector>
#endif
#include "I3D/render/IBManager.h"
#include "I3D/I3D.h"
#include "IGraph/IGraph.h"
#include <dxerr8.h>

// The free blocks C_IBuffer::m_Free joins a given-back block with (the names are guesses)
#define JOINED_NEXT 1                   // the block right after it
#define JOINED_PREV 2                   // the block right before it

// IGraph.cpp
extern IDirect3DDevice8 *m_pD3DDevice8;

// Logs a failed DirectX call with the original's __FILE__; the line is passed in
#define DX_ERROR(hr, line) dbgPrintf("!! Error detected: %s, File: %s, Line: %i !!", DXGetErrorString8(hr), \
    "C:\\MyProjects\\engine8\\I3D\\IBManager.cpp", line)

// GLOBAL: LS3DF 0x101b50f8
// GLOBAL: LS3DF11 0x101b2218
C_IBManager cIBMan;

// Inlined into C_IBManager::m_Alloc, its out-of-line copy dropped; the multiset's destructor its unwinding needs
// follows it (0x1005ab00)
C_IBuffer::C_IBuffer()
{
    data = NULL;
#if ENGINE_VERSION >= 3950
    flags = 0;
#endif
    usage = 0;
    ib = NULL;
    num_indices = 0;
    num_free = 0;
    pool = D3DPOOL_MANAGED;
#if ENGINE_VERSION >= 3950
    lock_index = -1;
    used_blocks.SetGrowSize(256);
    used_blocks.reserve(256);
#endif
}

// Clears the COMPLETE_IB_STRUCT of every block still given out, and unlocks the buffer (1.2 with Unlock()'s calls
// written out)
// FUNCTION: LS3DF 0x1005abf0
// FUNCTION: LS3DF11 0x100582a0
C_IBuffer::~C_IBuffer()
{
#if ENGINE_VERSION >= 3950
    IBBlock **p = &used_blocks[0];
    for (int i = used_blocks.size(); i--; p++) {
        memset((*p)->owner, 0, sizeof(COMPLETE_IB_STRUCT));
        delete *p;
    }
    std::multiset<IBBlock *, IBBlock_Less<IBBlock *> >::iterator it;
    for (it = free_blocks.begin(); it != free_blocks.end(); ++it)
        delete *it;
    if (data) {
        ib->Unlock();
        if (!(flags & D3DLOCK_READONLY)) {
            ib->Lock(0, 0, &data, 0);
            ib->Unlock();
        }
        data = NULL;
        m_RemoveLocked();
    }
#else
    // As VBManager.cpp's
    std::list<IBBlock *>::iterator i;
    for (i = used_blocks.begin(); i != used_blocks.end(); ++i) {
        memset((*i)->owner, 0, sizeof(COMPLETE_IB_STRUCT));
        delete *i;
    }
    std::multiset<IBBlock *, IBBlock_Less<IBBlock *> >::iterator it;
    for (it = free_blocks.begin(); it != free_blocks.end(); ++it)
        delete *it;
    Unlock();
#endif
    if (ib)
        ib->Release();
    if (pI3DDriver)
        pI3DDriver->m_RecomputeUsedVRAM();
}

// Creates the buffer, at least RB_MANAGER_MEM_SIZE bytes of indices, in the
// managed pool if it is static and processed in software, and locks it. Out of video memory it evicts managed
// resources and tries again, then tries the managed pool.
// FUNCTION: LS3DF 0x1005ae00
// FUNCTION: LS3DF11 0x100584a0
bool C_IBuffer::m_Init(uint usage, uint count)
{
    this->usage = usage;
    uint num = max(RB_MANAGER_MEM_SIZE / sizeof(ushort), count);
    num_indices = num;
    num_free = num;
    if (!(usage & D3DUSAGE_DYNAMIC) && (usage & D3DUSAGE_SOFTWAREPROCESSING))
        pool = D3DPOOL_MANAGED;
    else
        pool = D3DPOOL_DEFAULT;
    HRESULT hr = m_pD3DDevice8->CreateIndexBuffer(num_indices * sizeof(ushort), this->usage, D3DFMT_INDEX16, pool, &ib);
    if (FAILED(hr)) {
        m_pD3DDevice8->ResourceManagerDiscardBytes(0);
        hr = m_pD3DDevice8->CreateIndexBuffer(num_indices * sizeof(ushort), this->usage, D3DFMT_INDEX16, pool, &ib);
        if (FAILED(hr)) {
            pool = D3DPOOL_MANAGED;
            hr = m_pD3DDevice8->CreateIndexBuffer(num_indices * sizeof(ushort), this->usage, D3DFMT_INDEX16, pool, &ib);
            if (FAILED(hr)) {
#if ENGINE_VERSION >= 3950
                DX_ERROR(hr, 129);
                ib = NULL;
                ErrorHandler(I3DERR_OUTOFMEM, ERR_FATAL, NULL);
#else
                // 1.1 doesn't stop the game
                DX_ERROR(hr, 119);
                ib = NULL;
#endif
                return false;
            }
        }
    }
    free_blocks.insert(new IBBlock(NULL, 0, num_indices));
    pI3DDriver->m_RecomputeUsedVRAM();
#if ENGINE_VERSION >= 3950
    ib->Lock(0, 0, &data, this->usage & D3DUSAGE_DYNAMIC ? D3DLOCK_DISCARD : 0);
    lock_index = cIBMan.locked_buffers.size();
    cIBMan.locked_buffers.push_back(this);
#else
    ib->Lock(0, 0, &data, D3DLOCK_NOSYSLOCK);
#endif
    return true;
}

// Gives out count indices from the smallest free block that has room, and returns the first one's index, or -1
// FUNCTION: LS3DF 0x1005aff0
// FUNCTION: LS3DF11 0x10058670
int C_IBuffer::m_Alloc(uint count, COMPLETE_IB_STRUCT *owner)
{
    // ++it: with 1.1's std::list of used blocks, it++ leaves the insertion's pair constructor out of line (1.2 compiles
    // both alike)
    std::multiset<IBBlock *, IBBlock_Less<IBBlock *> >::iterator it;
    for (it = free_blocks.begin(); it != free_blocks.end(); ++it) {
        IBBlock *block = *it;
        int rest = block->size - count;
        if (rest >= 0) {
            block->owner = owner;
            used_blocks.push_back(block);
            free_blocks.erase(it);
            block->size = count;
            num_free -= count;
            if (rest > 0)
                free_blocks.insert(new IBBlock(NULL, block->index + count, rest));
            return block->index;
        }
    }
    return -1;
}

// Takes back the block that starts at index, joined with the free blocks next to it
// FUNCTION: LS3DF 0x1005b1b0
// FUNCTION: LS3DF11 0x10058810
bool C_IBuffer::m_Free(uint index)
{
#if ENGINE_VERSION >= 3950
    IBBlock **p = &used_blocks[0];
    for (int i = 0; i < used_blocks.size(); i++, p++) {
        IBBlock *block = *p;
#else
    std::list<IBBlock *>::iterator i;
    for (i = used_blocks.begin(); i != used_blocks.end(); ++i) {
        IBBlock *block = *i;
#endif
        if (block->index == index) {
            num_free += block->size;
            used_blocks.erase(i);
            uint start = block->index;
            uint size = block->size;
            uchar joined = 0;                   // JOINED_*
            // ++it, where the other loops have it++: each gives the original's inlining
            std::multiset<IBBlock *, IBBlock_Less<IBBlock *> >::iterator it;
        restart:
            for (it = free_blocks.begin(); it != free_blocks.end(); ++it) {
                IBBlock *b = *it;
                if (b->index == start + size) {
                    size += b->size;
                    free_blocks.erase(it);
                    delete b;
                    joined |= JOINED_NEXT;
                    if (joined != (JOINED_NEXT | JOINED_PREV))
                        goto restart;
                    break;
                }
                if (b->index + b->size == start) {
                    start = b->index;
                    size += b->size;
                    free_blocks.erase(it);
                    delete b;
                    joined |= JOINED_PREV;
                    if (joined != (JOINED_NEXT | JOINED_PREV))
                        goto restart;
                    break;
                }
            }
            if (joined > 0) {
                block->index = start;
                block->size = size;
            }
            free_blocks.insert(block);
            return true;
        }
    }
    return false;
}

// FUNCTION: LS3DF 0x1005b390
// FUNCTION: LS3DF11 0x100589c0
C_IBManager::C_IBManager()
{
#if ENGINE_VERSION >= 3950
    locked_buffers.reserve(256);
    locked_buffers.SetGrowSize(256);
#endif
}

// FUNCTION: LS3DF 0x1005b5c0
// FUNCTION: LS3DF11 0x10058a70
C_IBManager::~C_IBManager()
{
    // ++it, as in 1.1: 1.2 compiles it++ alike, but 1.1 inlines less with it, and the buffer tree's _Inc comes later
    std::multiset<C_IBuffer *, C_IBuffer_Less<C_IBuffer *> >::iterator it;
    for (it = buffers.begin(); it != buffers.end(); ++it)
        delete *it;
    buffers.clear();
}

// Gives out count indices of a buffer of the usage, from the first that has room, or from a new one
// FUNCTION: LS3DF 0x1005b6c0
// FUNCTION: LS3DF11 0x10058cc0
bool C_IBManager::m_Alloc(uint usage, uint count, COMPLETE_IB_STRUCT &ib)
{
    std::multiset<C_IBuffer *, C_IBuffer_Less<C_IBuffer *> >::iterator it;
#if ENGINE_VERSION >= 3950
    for (it = buffers.begin(); it != buffers.end(); it++) {
#else
    // ++it in 1.1, it++ in 1.2: each gives its original's inlining (the other does neither)
    for (it = buffers.begin(); it != buffers.end(); ++it) {
#endif
        C_IBuffer *buffer = *it;
        if (buffer->usage == usage && buffer->num_free >= count) {
            int base = buffer->m_Alloc(count, &ib);
            if (base != -1) {
                ib.buffer = buffer;
                ib.base = base;
                ib.ib = buffer->ib;
                return true;
            }
        }
    }
    C_IBuffer *buffer = new C_IBuffer;
    if (!buffer->m_Init(usage, count)) {
        delete buffer;
        return false;
    }
    buffers.insert(buffer);
    ib.buffer = buffer;
    ib.base = buffer->m_Alloc(count, &ib);
    ib.ib = buffer->ib;
    return true;
}

#if ENGINE_VERSION >= 3950
// 1.1's is inline (IBManager.h)
// FUNCTION: LS3DF 0x1005b940
void C_IBManager::m_Free(COMPLETE_IB_STRUCT &ib)
{
    if (ib.buffer)
        ib.buffer->m_Free(ib.base);
}
#endif

// FUNCTION: LS3DF 0x1005b960
// FUNCTION: LS3DF11 0x10058f30
void C_IBManager::m_UnlockAllIBuffers()
{
#if ENGINE_VERSION >= 3950
    C_IBuffer **p = &locked_buffers[0];
    for (int i = locked_buffers.size(); i--; p++) {
        (*p)->ib->Unlock();
        if (!((*p)->flags & D3DLOCK_READONLY)) {
            (*p)->ib->Lock(0, 0, &(*p)->data, 0);
            (*p)->ib->Unlock();
        }
        (*p)->data = NULL;
        (*p)->lock_index = -1;
    }
    locked_buffers.reset();
#else
    std::multiset<C_IBuffer *, C_IBuffer_Less<C_IBuffer *> >::iterator it;
    for (it = buffers.begin(); it != buffers.end(); ++it)
        (*it)->Unlock();
#endif
}

// Deletes the buffers that have nothing given out
// FUNCTION: LS3DF 0x1005b9d0
// FUNCTION: LS3DF11 0x10058fa0
void C_IBManager::m_FreeAllUnusedIBuffers()
{
    std::multiset<C_IBuffer *, C_IBuffer_Less<C_IBuffer *> >::iterator it;
restart:
#if ENGINE_VERSION >= 3950
    for (it = buffers.begin(); it != buffers.end(); it++) {
#else
    for (it = buffers.begin(); it != buffers.end(); ++it) {
#endif
        if ((*it)->num_free == (*it)->num_indices) {
            delete *it;
            buffers.erase(it);
            goto restart;
        }
    }
}

// FUNCTION: LS3DF 0x1005ba30
// FUNCTION: LS3DF11 0x10059000
void C_IBManager::m_FreeAllIBuffers()
{
    std::multiset<C_IBuffer *, C_IBuffer_Less<C_IBuffer *> >::iterator it;
restart:
#if ENGINE_VERSION >= 3950
    for (it = buffers.begin(); it != buffers.end(); it++) {
#else
    for (it = buffers.begin(); it != buffers.end(); ++it) {
#endif
        if ((*it)->used_blocks.size() || (*it)->free_blocks.size() != 1)
            dbgPrintf("C_IBManager::m_FreeAllIBManager() - WARNING! Releasing unreleased IndexBuffer !!! Some of meshes "
                "are still unreleased ?!");
        delete *it;
        buffers.erase(it);
        goto restart;
    }
}

// Deletes the buffers in the default pool, which a reset device loses
// FUNCTION: LS3DF 0x1005baa0
// FUNCTION: LS3DF11 0x10059070
void C_IBManager::m_FreeAllVRAMIBuffers()
{
    std::multiset<C_IBuffer *, C_IBuffer_Less<C_IBuffer *> >::iterator it;
restart:
#if ENGINE_VERSION >= 3950
    for (it = buffers.begin(); it != buffers.end(); it++) {
#else
    for (it = buffers.begin(); it != buffers.end(); ++it) {
#endif
        if ((*it)->pool == D3DPOOL_DEFAULT) {
            delete *it;
            buffers.erase(it);
            goto restart;
        }
    }
}

// Lists the buffers with their blocks in the log. Nothing calls it: the linker drops its copy.
void C_IBManager::m_DebugStatus2LOG()
{
    if (!buffers.size())
        return;
    dbgPrintf("\nINDEX BUFFER MANAGER LOG...");
    int i = 0;
    for (std::multiset<C_IBuffer *, C_IBuffer_Less<C_IBuffer *> >::iterator it = buffers.begin(); it != buffers.end();
#if ENGINE_VERSION >= 3950
            i++, it++) {
#else
            i++, ++it) {
#endif
        dbgPrintf("Index Buffer %i, FreeSize:%lu / %lu", i, (*it)->num_free, (*it)->num_indices);
        dbgPrintf("ALLOCATED BLOCKS:");
#if ENGINE_VERSION >= 3950
        for (int j = 0; j < (*it)->used_blocks.size(); j++)
            dbgPrintf("                Start Index:%lu, Size: %lu", (*it)->used_blocks[j]->index,
                (*it)->used_blocks[j]->size);
#else
        for (std::list<IBBlock *>::iterator u = (*it)->used_blocks.begin(); u != (*it)->used_blocks.end(); ++u)
            dbgPrintf("                Start Index:%lu, Size: %lu", (*u)->index, (*u)->size);
#endif
        dbgPrintf("FREE BLOCKS [SORTED]:");
        for (std::multiset<IBBlock *, IBBlock_Less<IBBlock *> >::iterator f = (*it)->free_blocks.begin();
                f != (*it)->free_blocks.end(); ++f)
            dbgPrintf("                Start Index:%lu, Size: %lu", (*f)->index, (*f)->size);
    }
}
