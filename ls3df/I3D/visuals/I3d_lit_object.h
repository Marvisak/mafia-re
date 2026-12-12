#pragma once

#include "I3D/I3d_common.h"
#include "I3D/visuals/I3d_object.h"

class LightMap;
struct RECTANGLE_INFO;

// A lit vertex: a vertex of the mesh's level in one of the lightmaps' rectangles (PC only; postProcess' message names
// pVI->rect, the rest is guessed). A vertex of faces in different rectangles has a lit vertex in each.
struct VERTEX_INFO {
    ushort vertex;                      // 0x00, the level's
    ushort rect;                        // 0x02, the rectangle's index
};

// A lit object's lighting of one level of its mesh (PS2 litLod, 0x74 bytes on PC; I3d_lit_object.cpp): a lod whose
// vertices take their colors from lightmaps, or from colors per vertex. The lightmaps' vertices are the lit vertices,
// rendered through an index buffer of their own; the colors are the level's vertices'. The m_ names are the
// messages' (m_pUV, m_pLitUV, m_numRectangles, m_numPIndex), the others are guessed in their style.
// VTABLE: LS3DF 0x1009be5c
// VTABLE: LS3DF11 0x10098e5c
class litLod : public lod {
    // The lit object builds it, draws it and loads it
    friend class I3D_lit_object;
public:
    litLod()
    {
        m_numLVertices = 0;
        m_pUV = NULL;
        m_pLitUV = NULL;
        unknown_3c = NULL;
        update_count = 0;
        m_pLM = NULL;
        m_numPIndex = 0;
        m_pPIndex = NULL;
        m_pRectangles = NULL;
        m_numRectangles = 0;
        memset(&m_IB, 0, sizeof(m_IB));
        m_pVI = NULL;
        memset(&m_PosVB, 0, sizeof(m_PosVB));
        m_MemSize = 0;
        dirty = true;
    }
    ~litLod();

    // Gives the lod its vertex buffer from the level's vertices: colored per vertex (flags bit 0), or the lit
    // vertices with their lightmap coordinates (PS2 name; the PC's parameters)
    bool Create(I3D_mesh_level *level, I3D_mesh_object *mesh, uint flags);
    // Packs the rectangles into the lightmap's texture and maps the lit vertices into it. Loaded, the index buffer was
    // read; else it is built from the faces' rectangles (PS2 name; the messages say postLoadProcess).
    bool postProcess(I3D_mesh_level *level, bool loaded);

    // The lit vertex of the vertex in the rectangle (PS2 name, inlined)
    int m_GetLVertex(ushort &vertex, ushort &rect)
    {
        VERTEX_INFO *vi = m_pVI;
        for (int i = 0; i < m_numLVertices; i++, vi++) {
            if (vi->vertex == vertex && vi->rect == rect)
                return i;
        }
        dbgPrintf("!! vertex not found GetLVertex() vertex:%d rectangle:%d", vertex, rect);
        return 0;
    }

    // The face group's faces' rectangles (PS2 name, inlined)
    void AddFGindex(ushort *indices, int index)
    {
        if (index >= m_numPIndex)
            dbgPrintf("!! Illegal order:%d  m_numPIndex:%d   litLod::AddFGindex()", index, m_numPIndex);
        else
            m_pPIndex[index] = indices;
    }

    // Room for the face groups' rectangles, cleared (PS2 name, inlined)
    bool SetNumFGI(int num)
    {
        uint size = num * sizeof(ushort *);
        m_pPIndex = (ushort **)new uchar[size];
        if (!m_pPIndex)
            return false;
        m_numPIndex = num;
        memset(m_pPIndex, 0, size);
        return true;
    }

private:
    int m_numLVertices;                 // 0x30, the lit vertices, or the level's vertices with colors
    I3D_text_coor *m_pUV;               // 0x34, the lit vertices' texture coordinates (the level's, postProcess)
    I3D_text_coor *m_pLitUV;            // 0x38, their lightmap coordinates, in their rectangles until postProcess
    void *unknown_3c;                   // 0x3c, freed only
    VERTEX_INFO *m_pVI;                 // 0x40
    union {
        uint *m_pColors;                // 0x44, the colors, one per vertex
        COMPLETE_VB_STRUCT m_PosVB;     // 0x44, the lightmaps': the lit vertices' positions, without hardware T&L
    };
    RECTANGLE_INFO *m_pRectangles;      // 0x50
    int m_numRectangles;                // 0x54
    LightMap *m_pLM;                    // 0x58, the rectangles packed into a texture
    int m_numPIndex;                    // 0x5c, the level's face groups
    ushort **m_pPIndex;                 // 0x60, for each face group its faces' rectangles
    COMPLETE_IB_STRUCT m_IB;            // 0x64, the faces in lit vertices
    uint m_MemSize;                     // 0x70, the lightmap's memory (m_CreateLM's), 0 for colors
};

// SYNTHETIC: LS3DF 0x10029f60
// SYNTHETIC: LS3DF11 0x100295f0
// litLod::`scalar deleting destructor'

// S_lit_level::mode, a lighting's kind, which litLod::Create takes as its flags (the names are guesses)
#define LITMODE_VERTEX 0x1              // colors per vertex
#define LITMODE_LIGHTMAP 0x2            // lightmaps
#define LITMODE_NUM_VERTS 0x4           // with colors per vertex: the file has their count first (Load)

#define I3D_MAX_LIT_LEVELS 6            // a lit object's lightings (the name is a guess, after I3D_MAX_LODS)

// One of a lit object's lightings (PC only, the names are guessed). PS2 has the same with three lods.
struct S_lit_level {
    bool constructed;                   // 0x00, by Construct or Load
    uint mode;                          // 0x04, LITMODE_*
    float resolution;                   // 0x08, Construct's, 5.0
    float angle;                        // 0x0c, 45.0
    litLod *lods[I3D_MAX_LODS];         // 0x10, one per level of the mesh
};

// I3D_lit_object::Construct's flags (the first two are Insanity3D's light computation flags, the same values and roles;
// the others' names are guesses)
#define I3D_LIGHT_GEO_COLLISIONS 0x1    // the I3DLIGHTMODE_SHADOW lights are tested for occlusion (VertexLightingProcess)
#define I3D_LIGHT_BLUR 0x4              // the lightmaps' rectangles are blurred
#define I3D_LIGHT_ONE_RECT 0x10         // all the faces in one rectangle, on the plane of the color argument as a normal
#define I3D_LIGHT_TEST_PATTERN 0x20     // a test pattern (borders, a checkerboard) instead of the lighting

// A visual whose mesh is lit by lightmaps, or by colors per vertex (PS2 I3D_lit_object, 0x370 bytes on PC;
// I3d_lit_object.cpp): it has six lightings, one of them active, which Construct computes from the scene's lights or
// Load reads. Its own virtual functions are in PS2's order.
// VTABLE: LS3DF 0x1009bd70 I3D_frame
// VTABLE: LS3DF11 0x10098d70 I3D_frame
// VTABLE: LS3DF 0x1009bd5c I3D_void_interface
// VTABLE: LS3DF11 0x10098d5c I3D_void_interface
class I3D_lit_object : public I3D_object {
    // The driver's CreateVisual makes it
    friend class I3D_driver;
    I3D_lit_object();
    ~I3D_lit_object();

public:
    virtual LS3D_RESULT __stdcall Duplicate(I3D_frame *const frame);
    virtual void m_AddFGroups();
    virtual void m_RenderFGroup(RENDER_FG_HELP_STRUCT *help);
    virtual void __stdcall SetMesh(I3D_mesh_object *const m, bool keep_lods);
    virtual void __stdcall UpdateVertices();
    virtual void __stdcall UpdateVertices(int index);
    virtual LS3D_RESULT __stdcall Construct(I3D_scene *scene, S_vector &color, float resolution, uint flags,
        I3D_LOAD_CB_PROC *cb, void *context);
    virtual LS3D_RESULT __stdcall Destruct(uint flags);
    virtual LS3D_RESULT __stdcall Load(int handle);
    virtual LS3D_RESULT __stdcall Save(int handle);
    virtual LS3D_RESULT __stdcall SetMode(uint mode);
    virtual void __stdcall SetActiveLevel(int index);
    virtual uint __stdcall GetTotalLMMemory();
    virtual int __stdcall GetNumRectInfos(int lod_index, int index);
    virtual RECTANGLE_INFO *__stdcall GetRectInfos(int lod_index, int index);
    virtual void __stdcall UpdateLMFromRectInfos(int lod_index, int index);
    virtual int __stdcall GetRectInfoFlags(int lod_index, int index, int flags);

    // The game's (the name is ours; defined behind the class)
    const S_lit_level &GetLevel(const int &index) const;

private:
    int active_level;                   // 0x21c, of levels
    S_lit_level levels[I3D_MAX_LIT_LEVELS]; // 0x220
};

// FUNCTION: GAME 0x47ada0
inline const S_lit_level &I3D_lit_object::GetLevel(const int &index) const
{
    return levels[index];
}

// SYNTHETIC: LS3DF 0x100215e0
// SYNTHETIC: LS3DF11 0x10021110
// I3D_lit_object::`scalar deleting destructor'

// The destructor m_AddFGroups registers for its static list of PrepareLights' colors (0x101b42f8, in a block, so not
// in the PDB), by name (see the scene's)
// SYNTHETIC: LS3DF 0x10028d20
// SYNTHETIC: LS3DF11 0x100283b0
// $E14

// The constructor of Construct's lists of the faces in each rectangle, out of line for the vector constructor iterator
// TEMPLATE: LS3DF 0x1002ad30
// TEMPLATE: LS3DF11 0x1002a000
// C_list<NEW_FACE_STRUCT>::C_list<NEW_FACE_STRUCT>

// TEMPLATE: LS3DF 0x1002ad50
// TEMPLATE: LS3DF11 0x1002a040
// C_list<VERTEX_STRUCT>::push_back

// TEMPLATE: LS3DF 0x1002add0
// TEMPLATE: LS3DF11 0x1002a0c0
// C_list<VERTEX_STRUCT>::operator[]

// The lit object file's timeGetTime wrapper
// FUNCTION: LS3DF 0x10026920
// FUNCTION: LS3DF11 0x100263c0
// GetMSCount
