// The vertex buffers (PS2 VBManager.cpp, __FILE__ C:\MyProjects\engine8\I3D\VBManager.cpp), at 0x10068880-0x10069e00
// in the original, then the multisets' out-of-line functions up to 0x1006ad40. The same code as IBManager.cpp, which
// it was probably copied from or to. The header's zero vector (0x101c5008) has its $E at 0x10069de0, among the
// multisets' functions: in 1.2 windows.h whole and <set> come first (see tools/autopch.py), which 1.1 lacks.
#if !defined(ENGINE_VERSION) || ENGINE_VERSION >= 3950  // 1.2 (ls3df.h, included below, sets its default)
#include <windows.h>
#include <set>
#endif
#include "I3D/render/VBManager.h"
#include "I3D/I3D.h"
#include "IGraph/IGraph.h"
#include <dxerr8.h>

// The free blocks C_VBuffer::m_Free joins a given-back block with (the names are guesses)
#define JOINED_NEXT 1                   // the block right after it
#define JOINED_PREV 2                   // the block right before it

// IGraph.cpp
extern IDirect3DDevice8 *m_pD3DDevice8;

// GLOBAL: LS3DF 0x101c5014
// GLOBAL: LS3DF11 0x101c2124
C_VBManager cVBMan;

// Out of line, where C_VBManager::m_Alloc calls it: it is just over VC6's /Ob2 limit for functions not declared
// inline, which IBManager.cpp's, two assignments shorter, is under. With num_free = 0 it is under too (m_Alloc then
// inlines it); num_free = num_vertices compiles to the same zero store (VC6 propagates it) and is a little more
// source, as is any assignment that leaves no code (a repeated one too).
// FUNCTION: LS3DF 0x100688b0
C_VBuffer::C_VBuffer()
{
    data = NULL;
#if ENGINE_VERSION >= 3950
    flags = 0;
#endif
    fvf = 0;
    usage = 0;
    vb = NULL;
    num_vertices = 0;
    num_free = num_vertices;
    pool = D3DPOOL_MANAGED;
    vertex_format = VF_LVERTEX;
#if ENGINE_VERSION >= 3950
    lock_index = -1;
    used_blocks.SetGrowSize(256);
    used_blocks.reserve(256);
#endif
}

// Clears the COMPLETE_VB_STRUCT of every block still given out, and unlocks the buffer
// FUNCTION: LS3DF 0x10068af0
// FUNCTION: LS3DF11 0x10065c80
C_VBuffer::~C_VBuffer()
{
#if ENGINE_VERSION >= 3950
    VBBlock **p = &used_blocks[0];
    for (int i = used_blocks.size(); i--; p++) {
        memset((*p)->owner, 0, sizeof(COMPLETE_VB_STRUCT));
        delete *p;
    }
    std::multiset<VBBlock *, VBBlock_Less<VBBlock *> >::iterator it;
    for (it = free_blocks.begin(); it != free_blocks.end(); ++it)
        delete *it;
#else
    // Both loops with ++, the free blocks' as a for: it++ or the while inline _Inc's _Min and leave the inlined
    // ~multiset's erase out of line
    std::list<VBBlock *>::iterator i;
    for (i = used_blocks.begin(); i != used_blocks.end(); ++i) {
        memset((*i)->owner, 0, sizeof(COMPLETE_VB_STRUCT));
        delete *i;
    }
    std::multiset<VBBlock *, VBBlock_Less<VBBlock *> >::iterator it;
    for (it = free_blocks.begin(); it != free_blocks.end(); ++it)
        delete *it;
#endif
    m_Unlock();
    if (vb)
        vb->Release();
    if (pI3DDriver)
        pI3DDriver->m_RecomputeUsedVRAM();
}

// Creates the buffer, at least 128 KB and count vertices, in the managed pool if it is static and processed in
// software, and locks it. Out of video memory it evicts managed resources and tries again, then tries the managed
// pool.
// FUNCTION: LS3DF 0x10068cf0
// FUNCTION: LS3DF11 0x10065e80
bool C_VBuffer::m_Init(uint fvf, uint usage, uint stride, uint count, VERTEX_FORMAT format)
{
    this->fvf = fvf;
    vertex_format = format;
    this->usage = usage;
    this->stride = stride;
    uint num = max(RB_MANAGER_MEM_SIZE / stride, count);
    num_vertices = num;
    num_free = num;
    if (!(usage & D3DUSAGE_DYNAMIC) && (usage & D3DUSAGE_SOFTWAREPROCESSING))
        pool = D3DPOOL_MANAGED;
    else
        pool = D3DPOOL_DEFAULT;
    HRESULT hr = m_pD3DDevice8->CreateVertexBuffer(num_vertices * stride, this->usage, this->fvf, pool, &vb);
    if (FAILED(hr)) {
        m_pD3DDevice8->ResourceManagerDiscardBytes(0);
        hr = m_pD3DDevice8->CreateVertexBuffer(num_vertices * stride, this->usage, this->fvf, pool, &vb);
        if (FAILED(hr)) {
            pool = D3DPOOL_MANAGED;
            hr = m_pD3DDevice8->CreateVertexBuffer(num_vertices * stride, this->usage, this->fvf, pool, &vb);
            if (FAILED(hr)) {
#if ENGINE_VERSION >= 3950
                dbgPrintf("!! Error detected: %s, File: %s, Line: %i !!, Bytes allocated: %i", DXGetErrorString8(hr),
                    "C:\\MyProjects\\engine8\\I3D\\VBManager.cpp", 134, num_vertices * stride);
                vb = NULL;
                ErrorHandler(I3DERR_OUTOFMEM, ERR_FATAL, NULL);
#else
                // 1.1 neither gives the size nor stops the game
                dbgPrintf("!! Error detected: %s, File: %s, Line: %i !!", DXGetErrorString8(hr),
                    "C:\\MyProjects\\engine8\\I3D\\VBManager.cpp", 125);
                vb = NULL;
#endif
                return false;
            }
        }
    }
    pI3DDriver->m_RecomputeUsedVRAM();
    free_blocks.insert(new VBBlock(NULL, 0, num_vertices));
#if ENGINE_VERSION >= 3950
    vb->Lock(0, 0, &data, this->usage & D3DUSAGE_DYNAMIC ? D3DLOCK_DISCARD : 0);
    lock_index = cVBMan.locked_buffers.size();
    cVBMan.locked_buffers.push_back(this);
#else
    vb->Lock(0, 0, &data, (this->usage & D3DUSAGE_DYNAMIC ? D3DLOCK_DISCARD : 0) | D3DLOCK_NOSYSLOCK);
#endif
    return true;
}

// Gives out count vertices from the smallest free block that has room, and returns the first one's index, or -1
// FUNCTION: LS3DF 0x10068f10
// FUNCTION: LS3DF11 0x10066080
int C_VBuffer::m_Alloc(uint count, COMPLETE_VB_STRUCT *owner)
{
    // ++it: with 1.1's std::list of used blocks, it++ leaves the insertion's pair constructor out of line (1.2 compiles
    // both alike)
    std::multiset<VBBlock *, VBBlock_Less<VBBlock *> >::iterator it;
    for (it = free_blocks.begin(); it != free_blocks.end(); ++it) {
        VBBlock *block = *it;
        int rest = block->size - count;
        if (rest >= 0) {
            block->owner = owner;
            used_blocks.push_back(block);
            free_blocks.erase(it);
            block->size = count;
            num_free -= count;
            if (rest > 0)
                free_blocks.insert(new VBBlock(NULL, block->index + count, rest));
            return block->index;
        }
    }
    return -1;
}

// Takes back the block that starts at index, joined with the free blocks next to it, and deletes the buffer if
// nothing is given out any more
// FUNCTION: LS3DF 0x100690d0
// FUNCTION: LS3DF11 0x10066220
bool C_VBuffer::m_Free(uint index)
{
#if ENGINE_VERSION >= 3950
    VBBlock **p = &used_blocks[0];
    for (int i = 0; i < used_blocks.size(); i++, p++) {
        VBBlock *block = *p;
#else
    std::list<VBBlock *>::iterator i;
    for (i = used_blocks.begin(); i != used_blocks.end(); ++i) {
        VBBlock *block = *i;
#endif
        if (block->index == index) {
            num_free += block->size;
            used_blocks.erase(i);
            uint start = block->index;
            uint size = block->size;
            uchar joined = 0;                   // JOINED_*
            // ++it, where the other loops have it++: each gives the original's inlining
            std::multiset<VBBlock *, VBBlock_Less<VBBlock *> >::iterator it;
        restart:
            for (it = free_blocks.begin(); it != free_blocks.end(); ++it) {
                VBBlock *b = *it;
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
            cVBMan.m_FreeAllUnusedVBuffers(this);
            return true;
        }
    }
    return false;
}

// FUNCTION: LS3DF 0x100692b0
// FUNCTION: LS3DF11 0x100663e0
C_VBManager::C_VBManager()
{
#if ENGINE_VERSION >= 3950
    locked_buffers.reserve(256);
    locked_buffers.SetGrowSize(256);
#endif
}

// FUNCTION: LS3DF 0x100694e0
// FUNCTION: LS3DF11 0x10066490
C_VBManager::~C_VBManager()
{
    // ++it, as in 1.1: 1.2 compiles it++ alike, but 1.1 inlines less with it
    std::multiset<C_VBuffer *, C_VBuffer_Less<C_VBuffer *> >::iterator it;
    for (it = buffers.begin(); it != buffers.end(); ++it)
        delete *it;
    buffers.clear();
}

// Gives out count vertices of a buffer of the format and usage, from the first that has room, or from a new one,
// which is the only way if exclusive is set
// FUNCTION: LS3DF 0x100695e0
// FUNCTION: LS3DF11 0x100666e0
bool C_VBManager::m_Alloc(uint fvf, uint usage, uint stride, uint count, COMPLETE_VB_STRUCT &vb, VERTEX_FORMAT format,
    bool exclusive)
{
    if (!exclusive) {
        std::multiset<C_VBuffer *, C_VBuffer_Less<C_VBuffer *> >::iterator it;
        for (it = buffers.begin(); it != buffers.end(); ++it) {
            C_VBuffer *buffer = *it;
            if (buffer->fvf == fvf && buffer->usage == usage && buffer->num_free >= count) {
                int base = buffer->m_Alloc(count, &vb);
                if (base != -1) {
                    vb.buffer = buffer;
                    vb.base = base;
                    vb.vb = buffer->vb;
                    return true;
                }
            }
        }
    }
    C_VBuffer *buffer = new C_VBuffer;
    if (!buffer->m_Init(fvf, usage, stride, count, format)) {
        delete buffer;
        return false;
    }
    buffers.insert(buffer);
    vb.buffer = buffer;
    vb.base = buffer->m_Alloc(count, &vb);
    vb.vb = buffer->vb;
    return true;
}

#if ENGINE_VERSION >= 3950
// 1.1's is inline (VBManager.h)
// FUNCTION: LS3DF 0x100697c0
void C_VBManager::m_Free(COMPLETE_VB_STRUCT &vb)
{
    if (vb.buffer)
        vb.buffer->m_Free(vb.base);
}
#endif

// FUNCTION: LS3DF 0x100697e0
// FUNCTION: LS3DF11 0x10066980
void C_VBManager::m_UnlockAllVBuffers()
{
#if ENGINE_VERSION >= 3950
    C_VBuffer **p = &locked_buffers[0];
    for (int i = locked_buffers.size(); i--; p++) {
        (*p)->vb->Unlock();
        (*p)->data = NULL;
        (*p)->lock_index = -1;
    }
    locked_buffers.reset();
#else
    std::multiset<C_VBuffer *, C_VBuffer_Less<C_VBuffer *> >::iterator it;
    for (it = buffers.begin(); it != buffers.end(); ++it)
        (*it)->m_Unlock();
#endif
}

// Deletes the buffer if it has nothing given out, or without one every buffer that has nothing given out
// FUNCTION: LS3DF 0x10069820
// FUNCTION: LS3DF11 0x100669f0
void C_VBManager::m_FreeAllUnusedVBuffers(C_VBuffer *buffer)
{
    std::multiset<C_VBuffer *, C_VBuffer_Less<C_VBuffer *> >::iterator it, it1;
    if (buffer) {
        if (buffer->num_free == buffer->num_vertices) {
#if ENGINE_VERSION >= 3950
            for (it1 = buffers.begin(); it1 != buffers.end(); it1++) {
#else
            for (it1 = buffers.begin(); it1 != buffers.end(); ++it1) {
#endif
                if (*it1 == buffer) {
                    buffers.erase(it1);
                    break;
                }
            }
            delete buffer;
        }
    } else {
    restart:
#if ENGINE_VERSION >= 3950
        for (it = buffers.begin(); it != buffers.end(); it++) {
#else
        for (it = buffers.begin(); it != buffers.end(); ++it) {
#endif
            if ((*it)->num_free == (*it)->num_vertices) {
                delete *it;
                buffers.erase(it);
                goto restart;
            }
        }
    }
}

// FUNCTION: LS3DF 0x100698e0
// FUNCTION: LS3DF11 0x10066ab0
void C_VBManager::m_FreeAllVBuffers()
{
    std::multiset<C_VBuffer *, C_VBuffer_Less<C_VBuffer *> >::iterator it;
restart:
#if ENGINE_VERSION >= 3950
    for (it = buffers.begin(); it != buffers.end(); it++) {
#else
    for (it = buffers.begin(); it != buffers.end(); ++it) {
#endif
        if ((*it)->used_blocks.size() || (*it)->free_blocks.size() != 1)
            dbgPrintf("C_VBManager::m_FreeAllVBManager() - WARNING! Releasing unreleased VertexBuffer !!! Some of meshes "
                "are still unreleased ?!");
        delete *it;
        buffers.erase(it);
        goto restart;
    }
}

// Deletes the buffers in the default pool, which a reset device loses
// FUNCTION: LS3DF 0x10069950
// FUNCTION: LS3DF11 0x10066b20
void C_VBManager::m_FreeAllVRAMVBuffers()
{
    std::multiset<C_VBuffer *, C_VBuffer_Less<C_VBuffer *> >::iterator it;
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
void C_VBManager::m_DebugStatus2LOG()
{
    if (!buffers.size())
        return;
    dbgPrintf("\nVERTEX BUFFER MANAGER LOG...");
    int i = 0;
    for (std::multiset<C_VBuffer *, C_VBuffer_Less<C_VBuffer *> >::iterator it = buffers.begin(); it != buffers.end();
#if ENGINE_VERSION >= 3950
            i++, it++) {
#else
            i++, ++it) {
#endif
        dbgPrintf("Vertex Buffer %i, Stride: %lu, FreeSize:%lu / %lu", i, (*it)->stride, (*it)->num_free,
            (*it)->num_vertices);
        dbgPrintf("ALLOCATED BLOCKS:");
#if ENGINE_VERSION >= 3950
        for (int j = 0; j < (*it)->used_blocks.size(); j++)
            dbgPrintf("                Start Index:%lu, Size: %lu", (*it)->used_blocks[j]->index,
                (*it)->used_blocks[j]->size);
#else
        for (std::list<VBBlock *>::iterator u = (*it)->used_blocks.begin(); u != (*it)->used_blocks.end(); ++u)
            dbgPrintf("                Start Index:%lu, Size: %lu", (*u)->index, (*u)->size);
#endif
        dbgPrintf("FREE BLOCKS [SORTED]:");
        for (std::multiset<VBBlock *, VBBlock_Less<VBBlock *> >::iterator f = (*it)->free_blocks.begin();
                f != (*it)->free_blocks.end(); ++f)
            dbgPrintf("                Start Index:%lu, Size: %lu", (*f)->index, (*f)->size);
    }
}
