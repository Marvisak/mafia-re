// The graphics interface (PS2 IGraph.cpp): the window, Direct3D 8, DirectInput 8 and the timer, at
// 0x1006bd40-0x10073398 in the original. The file defines all of IGraph's globals; the header's zero vector has its
// $E in the middle (0x1006deb0, directly after WindowProc; see tools/autopch.py). The out-of-line copies of C_string's
// inline functions (common/C_string.h) lie together, from 0x1006fe20 to 0x10070100, after Init and its
// SortModesCallback (defined at PS2's place, before Init, so that it follows Init). Both places need the string's
// inline code behind the math header (through IGraph.h, as H&D Deluxe's IGraph files include it after their own
// headers; the engine's other files have it in front, I3D/I3d_common.h), <algorithm> between them, and <windows.h>
// whole and <new> in front, which put the $E after WindowProc. H&D's IGraph.cpp starts with <windows.h> whole (its
// all.h) and includes <algorithm>; <new> is the one header whose weight fits (a guess). Not in IGraph.h: its other
// files' destructors show no <new>, which every STL header brings.
//
// The .bss: VC6's hash (tools/bsshash.py) puts the PS2 names at their PC addresses, so the PC's names are the PS2
// ones where a PS2 name fits; the PC-only globals' names are guesses. The globals initialized to zero follow, in
// declaration order (from m_Sleeping at 0x101c59ac).
#include <windows.h>
#include <new>
#include "I3D/I3d_math.h"
#include <algorithm>
#include "IGraph/IGraph.h"
#include "I3D/I3D.h"
#include "I3D/render/IBManager.h"
#include "I3D/render/VBManager.h"
#include "ISound/ISound.h"
#include "res/resource.h"
#include "rw_data.h"

#define DIRECTINPUT_VERSION 0x0800
#include <dinput.h>
#include <dxerr8.h>

#include <stdio.h>
#include <stdlib.h>
#include <time.h>
// <new> (or any STL header, which includes it: the buffer managers' headers include <set>) declares operator delete
// throw(), so VC6 doesn't set the EH state before a C_string's destructor (CreateITexture, WindowProc,
// C_string::operator+). The other files' destructors set it: they didn't include it.
#include <new>

// The keyboard's keys (DirectInput's state has a byte for each), the characters WM_CHAR queues (from index 1) and the
// keys DefineKeys takes (a bit of ReadKeys' result for each). The names are guesses.
#define IGRAPH_NUM_KEYS 256
#define IGRAPH_KEY_BUFFER_SIZE 32
#define IGRAPH_READ_KEYS_MAX 64

// Guards the frame counter of the game's render thread (PC only)
// GLOBAL: LS3DF 0x101c52a0
// GLOBAL: LS3DF11 0x101c23a0
CRITICAL_SECTION m_TextureManagerCriticalSection;

// GLOBAL: LS3DF 0x101c52b8
// GLOBAL: LS3DF11 0x101c23b8
uint m_InternalTimer;

// GLOBAL: LS3DF 0x101c52bc
// GLOBAL: LS3DF11 0x101c23bc
static uint m_KBInitFlags;

// GLOBAL: LS3DF 0x101c52c0
// GLOBAL: LS3DF11 0x101c23c0
D3DPRESENT_PARAMETERS m_D3DPresentParams;

// GLOBAL: LS3DF 0x101c52f4
// GLOBAL: LS3DF11 0x101c23f4
D3DFORMAT m_TrueColorTexturePixelFormat;

// GLOBAL: LS3DF 0x101c52f8
// GLOBAL: LS3DF11 0x101c23f8
uint m_CurrFogColor;

// GLOBAL: LS3DF 0x101c52fc
// GLOBAL: LS3DF11 0x101c23fc
uint m_CurrZBias;

// GLOBAL: LS3DF 0x101c5300
// GLOBAL: LS3DF11 0x101c2400
uchar m_KeyboardData[IGRAPH_NUM_KEYS];

// GLOBAL: LS3DF 0x101c5400
// GLOBAL: LS3DF11 0x101c2500
D3DTEXTUREOP m_Modulate2X;

// GLOBAL: LS3DF 0x101c5404
// GLOBAL: LS3DF11 0x101c2504
bool m_LeftHandedMouse;

// GLOBAL: LS3DF 0x101c5408
// GLOBAL: LS3DF11 0x101c2508
HWND m_ChildHWnd;

// GLOBAL: LS3DF 0x101c540c
// GLOBAL: LS3DF11 0x101c250c
D3DFORMAT m_DXTTexturePixelFormat;

// The index buffer's next free index (PC only; the name is a guess: bucket 253..274)
// GLOBAL: LS3DF 0x101c5410
// GLOBAL: LS3DF11 0x101c2510
int m_CurrIndexPosition;

// GLOBAL: LS3DF 0x101c5434
// GLOBAL: LS3DF11 0x101c2534
IDirectInputDevice8A *m_pDIKeyboard8;

// GLOBAL: LS3DF 0x101c5458
// GLOBAL: LS3DF11 0x101c2558
HWND m_MainHWnd;

// GLOBAL: LS3DF 0x101c545c
// GLOBAL: LS3DF11 0x101c255c
D3DTEXTUREOP m_CurrColorOp;

// GLOBAL: LS3DF 0x101c5460
// GLOBAL: LS3DF11 0x101c2560
D3DFORMAT m_Alpha1TexturePixelFormat;

// GLOBAL: LS3DF 0x101c5464
// GLOBAL: LS3DF11 0x101c2564
D3DFORMAT m_AlphaTexturePixelFormat;

// GLOBAL: LS3DF 0x101c5468
// GLOBAL: LS3DF11 0x101c2568
int m_MouseMode;                        // MOUSEMODE_*

// Nothing reads it in 1.2 (3.76's name)
// GLOBAL: LS3DF 0x101c5470
// GLOBAL: LS3DF11 0x101c2570
uint m_TickCountFromInit;

// GLOBAL: LS3DF 0x101c546c
// GLOBAL: LS3DF11 0x101c256c
static uint m_KBLastChar;

// GLOBAL: LS3DF 0x101c5474
// GLOBAL: LS3DF11 0x101c2574
uint m_CurrBlendState;

// GLOBAL: LS3DF 0x101c5478
// GLOBAL: LS3DF11 0x101c2578
static uint m_KBLastKey;

// GLOBAL: LS3DF 0x101c547c
// GLOBAL: LS3DF11 0x101c257c
IDirect3D8 *m_pD3D8;

// What DrawPrimitiveList or SetVertexFormat (render.h) set last, a VERTEX_FORMAT
// GLOBAL: LS3DF 0x101c5480
// GLOBAL: LS3DF11 0x101c2580
VERTEX_FORMAT m_CurrVertexFormat;

// Declared before m_OldKeyboardData, which shares its .bss bucket (3.76's order)
// GLOBAL: LS3DF 0x101c5588
// GLOBAL: LS3DF11 0x101c2688
uint m_MaxTextureHeight;

// GLOBAL: LS3DF 0x101c5488
// GLOBAL: LS3DF11 0x101c2588
uchar m_OldKeyboardData[IGRAPH_NUM_KEYS];

// GLOBAL: LS3DF 0x101c558c
// GLOBAL: LS3DF11 0x101c268c
D3DCULL m_CurrCullState;

// GLOBAL: LS3DF 0x101c5590
// GLOBAL: LS3DF11 0x101c2690
D3DVIEWPORT8 m_D3DViewPort8;

// GLOBAL: LS3DF 0x101c55a8
// GLOBAL: LS3DF11 0x101c26a8
float m_CurrFogEnd;

// GLOBAL: LS3DF 0x101c55ac
// GLOBAL: LS3DF11 0x101c26ac
IDirectInput8A *m_pDI8;

// The sizes of IGraph's dynamic buffers (PC only, names guessed): vertices, and indices for faces of three
#define IGRAPH_VB_SIZE 15000
#define IGRAPH_IB_SIZE 45000

// IGraph's part of a dynamic vertex buffer, for DrawIndexedPrimitiveList (PC only)
// GLOBAL: LS3DF 0x101c55b0
// GLOBAL: LS3DF11 0x101c26b0
COMPLETE_VB_STRUCT m_GlobalComplVBStr;

// GLOBAL: LS3DF 0x101c55bc
// GLOBAL: LS3DF11 0x101c26bc
IGRAPH_INIT_DESC m_InitDesc;

// GLOBAL: LS3DF 0x101c55f4
// GLOBAL: LS3DF11 0x101c26f4
int m_CurrFogType;

// GLOBAL: LS3DF 0x101c55f8
// GLOBAL: LS3DF11 0x101c26f8
uchar m_ReadKeysBuffer[IGRAPH_READ_KEYS_MAX];

// GLOBAL: LS3DF 0x101c5638
// GLOBAL: LS3DF11 0x101c2738
D3DFORMAT m_TexturePixelFormat;

// GLOBAL: LS3DF 0x101c563c
// GLOBAL: LS3DF11 0x101c273c
uint m_HardwareCaps;

// The mouse's capabilities (PC only)
// GLOBAL: LS3DF 0x101c5640
// GLOBAL: LS3DF11 0x101c2740
DIDEVCAPS m_MouseCaps;

// The characters of WM_CHAR, from index 1
// GLOBAL: LS3DF 0x101c5670
// GLOBAL: LS3DF11 0x101c2770
static uint m_KeyBuffer[IGRAPH_KEY_BUFFER_SIZE];

// GLOBAL: LS3DF 0x101c56f0
// GLOBAL: LS3DF11 0x101c27f0
DIMOUSESTATE m_MouseData;

// GLOBAL: LS3DF 0x101c5700
// GLOBAL: LS3DF11 0x101c2800
D3DFORMAT m_DXTAlphaTexturePixelFormat;

// GLOBAL: LS3DF 0x101c5704
// GLOBAL: LS3DF11 0x101c2804
uint m_CurrAlphaState;

// The name of a key, from GetKeyName (PC only; the name is a guess: bucket 759..784)
// GLOBAL: LS3DF 0x101c5718
// GLOBAL: LS3DF11 0x101c2818
DIPROPSTRING m_KeyNameDesc;

// GLOBAL: LS3DF 0x101c5930
// GLOBAL: LS3DF11 0x101c2a30
uint m_CurrFogState;

// What DXS_CLIPPING was set to (PC only)
// GLOBAL: LS3DF 0x101c5934
// GLOBAL: LS3DF11 0x101c2a34
uint m_CurrClipState;

// GLOBAL: LS3DF 0x101c593c
// GLOBAL: LS3DF11 0x101c2a3c
uint m_MaxTextureWidth;

// The render thread's id (PC only)
// GLOBAL: LS3DF 0x101c5938
// GLOBAL: LS3DF11 0x101c2a38
DWORD m_TextureManagerThreadID;

// GLOBAL: LS3DF 0x101c5940
// GLOBAL: LS3DF11 0x101c2a40
static uint m_KBLastChar1;

// GLOBAL: LS3DF 0x101c5944
// GLOBAL: LS3DF11 0x101c2a44
D3DCULL m_CullMode;

// Nothing reads it in 1.2 (3.76's name)
// GLOBAL: LS3DF 0x101c5948
// GLOBAL: LS3DF11 0x101c2a48
uint m_CurrFogColorH;

// GLOBAL: LS3DF 0x101c595c
// GLOBAL: LS3DF11 0x101c2a5c
IDirectInputDevice8A *m_pDIMouse8;

// GLOBAL: LS3DF 0x101c5960
// GLOBAL: LS3DF11 0x101c2a60
D3DTEXTUREOP m_CurrColorOp1;

// GLOBAL: LS3DF 0x101c5964
// GLOBAL: LS3DF11 0x101c2a64
D3DTEXTUREOP m_CurrColorOp2;

// GLOBAL: LS3DF 0x101c5968
// GLOBAL: LS3DF11 0x101c2a68
float m_CurrFogStart;

// What Init found the hardware lacks or gets wrong (PROBLEM_*, I3D/render/render_state.h)
// GLOBAL: LS3DF 0x101c5970
// GLOBAL: LS3DF11 0x101c2a70
uint m_ProblemFlags;

// GLOBAL: LS3DF 0x101c5974
// GLOBAL: LS3DF11 0x101c2a74
D3DTEXTUREOP m_CurrAlphaOp;

// The vertex buffer's next free vertex (PC only; the name is a guess: bucket 918..975)
// GLOBAL: LS3DF 0x101c5978
// GLOBAL: LS3DF11 0x101c2a78
int m_CurrVertexPos;

// GLOBAL: LS3DF 0x101c597c
// GLOBAL: LS3DF11 0x101c2a7c
IDirect3DDevice8 *m_pD3DDevice8;

// GLOBAL: LS3DF 0x101c5980
// GLOBAL: LS3DF11 0x101c2a80
D3DTEXTUREADDRESS m_CurrAddressU;

// GLOBAL: LS3DF 0x101c5984
// GLOBAL: LS3DF11 0x101c2a84
D3DTEXTUREADDRESS m_CurrAddressV;

// GLOBAL: LS3DF 0x101c5988
// GLOBAL: LS3DF11 0x101c2a88
POINT m_MousePos;

// And of a dynamic index buffer (PC only)
// GLOBAL: LS3DF 0x101c5990
// GLOBAL: LS3DF11 0x101c2a90
COMPLETE_IB_STRUCT m_GlobalComplIBStr;

// The globals with dynamic initializers, in the order the original constructs them (.CRT$XCU)

// GLOBAL: LS3DF 0x101c5424
// GLOBAL: LS3DF11 0x101c2524
C_list<void *> m_DlgHWndList;

// The window's title, and the title from before the engine fell asleep (PC only), constructed by one $E
// GLOBAL: LS3DF 0x101c5420
// GLOBAL: LS3DF11 0x101c2520
// m_AppName
// GLOBAL: LS3DF 0x101c5484
// GLOBAL: LS3DF11 0x101c2584
// m_OldAppName
C_string m_AppName, m_OldAppName;

// GLOBAL: LS3DF 0x101c599c
// GLOBAL: LS3DF11 0x101c2a9c
C_list<D3DDISPLAYMODE> m_AdapterModeList(8);

// GLOBAL: LS3DF 0x101c594c
// GLOBAL: LS3DF11 0x101c2a4c
C_list<D3DFORMAT> m_AdapterFormatList;

// GLOBAL: LS3DF 0x101c5448
// GLOBAL: LS3DF11 0x101c2548
C_list<ITexture *> m_CachedTextureList(0x400);

// GLOBAL: LS3DF 0x101c5438
// GLOBAL: LS3DF11 0x101c2538
C_list<ITexture *> m_UncachedTextureList(0x400);

// GLOBAL: LS3DF 0x101c5708
// GLOBAL: LS3DF11 0x101c2808
C_list<char *> m_MapsList;

// Declared after m_ProblemFlags, in the same .bss bucket
// GLOBAL: LS3DF 0x101c596c
// GLOBAL: LS3DF11 0x101c2a6c
static uint m_FPSTimer = timeGetTime();

// Initialized to zero, so in declaration order

// GLOBAL: LS3DF 0x101c59ac
// GLOBAL: LS3DF11 0x101c2aac
bool m_Sleeping = false;

// GLOBAL: LS3DF 0x101c59ad
// GLOBAL: LS3DF11 0x101c2aad
bool m_DisableSleeping = false;

// GLOBAL: LS3DF 0x101c59ae
// GLOBAL: LS3DF11 0x101c2aae
ushort m_TextureUID = 0;

// GLOBAL: LS3DF 0x101c59b0
// GLOBAL: LS3DF11 0x101c2ab0
bool m_InitIsOK = false;

// GLOBAL: LS3DF 0x101c59b1
// GLOBAL: LS3DF11 0x101c2ab1
bool m_KeyboardInitIsOK = false;

// GLOBAL: LS3DF 0x101c59b2
// GLOBAL: LS3DF11 0x101c2ab2
bool m_MouseInitIsOK = false;

// GLOBAL: LS3DF 0x101c59b3
// GLOBAL: LS3DF11 0x101c2ab3
bool m_SceneBegun = false;

// The vertex shaders ResetDevice creates: positions; positions, colors and texture coordinates (the
// default for LS3D_STREAM_LVERTEX); the same with two sets of texture coordinates
// GLOBAL: LS3DF 0x101c59b4
// GLOBAL: LS3DF11 0x101c2ab4
DWORD m_VertexVS = 0;

// GLOBAL: LS3DF 0x101c59b8
// GLOBAL: LS3DF11 0x101c2ab8
DWORD m_LVertexVS = 0;

// GLOBAL: LS3DF 0x101c59bc
// GLOBAL: LS3DF11 0x101c2abc
DWORD m_LVertex2VS = 0;

// GLOBAL: LS3DF 0x101c59c0
// GLOBAL: LS3DF11 0x101c2ac0
DWORD m_StateBlock = 0;

// GLOBAL: LS3DF 0x101c59c4
// GLOBAL: LS3DF11 0x101c2ac4
static int m_FPSCounter = 0;

// GLOBAL: LS3DF 0x101c59c8
// GLOBAL: LS3DF11 0x101c2ac8
static int m_FPSResult = 0;

// Whether Present shows the frame rate (PC only)
// GLOBAL: LS3DF 0x101c59cc
// GLOBAL: LS3DF11 0x101c2acc
bool m_ShowFPS = false;

// Ctrl+Alt+Shift+F11 toggles it, as F12 does m_ShowFPS; nothing reads it (PC only, the name is a guess)
// GLOBAL: LS3DF 0x101c59cd
// GLOBAL: LS3DF11 0x101c2acd
bool m_F11Toggle = false;

// Whether the game's render thread runs (PC only)
// GLOBAL: LS3DF 0x101c59ce
// GLOBAL: LS3DF11 0x101c2ace
bool m_TextureManagerThreadCanRun = false;

// The game's render thread, suspended while the engine sleeps (PC only)
// GLOBAL: LS3DF 0x101c59d0
// GLOBAL: LS3DF11 0x101c2ad0
HANDLE m_hTextureManager = NULL;

// The alpha reference of DXS_ALPHA mode 3
// GLOBAL: LS3DF 0x100a9948
// GLOBAL: LS3DF11 0x100a6a68
uint m_AlphaRefValue = 0x20;

// The device type, D3DDEVTYPE_REF with IGRAPH_REFERENCE
// GLOBAL: LS3DF 0x100a994c
// GLOBAL: LS3DF11 0x100a6a6c
D3DDEVTYPE m_D3DDevType = D3DDEVTYPE_HAL;

// GLOBAL: LS3DF 0x100a9950
// GLOBAL: LS3DF11 0x100a6a70
uint m_CurrZCompare = ZFUNC_LESSEQUAL;

// The frames presented, counted for the game's render thread (PC only)
// GLOBAL: LS3DF 0x100a9954
// GLOBAL: LS3DF11 0x100a6a74
int m_FrameCounter = 1;

// The characters of the keys, without and with shift, for TranslateKey (PC only)
struct S_key_char {
    uchar key;                          // DIK_*
    char c;
    char shift_c;
};

// GLOBAL: LS3DF 0x100a9958
// GLOBAL: LS3DF11 0x100a6a78
S_key_char key_table[] = {
    {DIK_SPACE, ' ', ' '},
    {DIK_0, '0', ')'},
    {DIK_1, '1', '!'},
    {DIK_2, '2', '@'},
    {DIK_3, '3', '#'},
    {DIK_4, '4', '$'},
    {DIK_5, '5', '%'},
    {DIK_6, '6', '^'},
    {DIK_7, '7', '&'},
    {DIK_8, '8', '*'},
    {DIK_9, '9', '('},
    {DIK_A, 'a', 'A'},
    {DIK_B, 'b', 'B'},
    {DIK_C, 'c', 'C'},
    {DIK_D, 'd', 'D'},
    {DIK_E, 'e', 'E'},
    {DIK_F, 'f', 'F'},
    {DIK_G, 'g', 'G'},
    {DIK_H, 'h', 'H'},
    {DIK_I, 'i', 'I'},
    {DIK_J, 'j', 'J'},
    {DIK_K, 'k', 'K'},
    {DIK_L, 'l', 'L'},
    {DIK_M, 'm', 'M'},
    {DIK_N, 'n', 'N'},
    {DIK_O, 'o', 'O'},
    {DIK_P, 'p', 'P'},
    {DIK_Q, 'q', 'Q'},
    {DIK_R, 'r', 'R'},
    {DIK_S, 's', 'S'},
    {DIK_T, 't', 'T'},
    {DIK_U, 'u', 'U'},
    {DIK_V, 'v', 'V'},
    {DIK_W, 'w', 'W'},
    {DIK_X, 'x', 'X'},
    {DIK_Y, 'y', 'Y'},
    {DIK_Z, 'z', 'Z'},
    {DIK_NUMPAD0, '0', '0'},
    {DIK_NUMPAD1, '1', '1'},
    {DIK_NUMPAD2, '2', '2'},
    {DIK_NUMPAD3, '3', '3'},
    {DIK_NUMPAD4, '4', '4'},
    {DIK_NUMPAD5, '5', '5'},
    {DIK_NUMPAD6, '6', '6'},
    {DIK_NUMPAD7, '7', '7'},
    {DIK_NUMPAD8, '8', '8'},
    {DIK_NUMPAD9, '9', '9'},
    {DIK_MULTIPLY, '*', '*'},
    {DIK_ADD, '+', '+'},
    {DIK_SUBTRACT, '-', '-'},
    {DIK_DECIMAL, '.', '.'},
    {DIK_DIVIDE, '/', '/'},
    {DIK_SEMICOLON, ';', ':'},
    {DIK_EQUALS, '=', '+'},
    {DIK_COMMA, ',', '<'},
    {DIK_MINUS, '-', '_'},
    {DIK_PERIOD, '.', '>'},
    {DIK_SLASH, '/', '?'},
    {DIK_GRAVE, '`', '~'},
    {DIK_LBRACKET, '[', '{'},
    {DIK_BACKSLASH, '\\', '|'},
    {DIK_RBRACKET, ']', '}'},
    {DIK_APOSTROPHE, '\'', '"'},
    {0, 0, 0},
};

LRESULT CALLBACK WindowProc(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam);
static int __cdecl SortModesCallback(const void *a, const void *b);
LS3D_RESULT ResetDevice(bool reset);
C_string m_SearchFullNameInList(C_list<char *> *list, const char *name);

// FUNCTION: LS3DF 0x1006bf80
// FUNCTION: LS3DF11 0x10069010
IGraph::IGraph()
{
    m_InitIsOK = false;
    memset(&m_InitDesc, 0, sizeof(m_InitDesc));
    memset(&m_D3DViewPort8, 0, sizeof(m_D3DViewPort8));
    m_MainHWnd = NULL;
    m_ChildHWnd = NULL;
    m_pD3D8 = NULL;
    m_pD3DDevice8 = NULL;
    m_MaxTextureWidth = 0;
    m_MaxTextureHeight = 0;
    m_VertexVS = 0;
    m_AppName = "LS3D";
    memset(&m_D3DPresentParams, 0, sizeof(m_D3DPresentParams));
    memset(m_KeyboardData, 0, sizeof(m_KeyboardData));
    memset(m_OldKeyboardData, 0, sizeof(m_OldKeyboardData));
    memset(m_ReadKeysBuffer, 0, sizeof(m_ReadKeysBuffer));
    memset(&m_MouseData, 0, sizeof(m_MouseData));
    memset(&m_GlobalComplVBStr, 0, sizeof(m_GlobalComplVBStr));
    m_StateBlock = 0;
    m_pDI8 = NULL;
    m_pDIKeyboard8 = NULL;
    m_KeyboardInitIsOK = false;
    m_pDIMouse8 = NULL;
    m_MouseInitIsOK = false;
    m_MousePos.y = 0;
    m_MousePos.x = 0;
    m_MouseMode = MOUSEMODE_NONE;
    m_LeftHandedMouse = false;
    m_CurrVertexPos = 0;
    m_CurrIndexPosition = 0;
    memset(&m_GlobalComplIBStr, 0, sizeof(m_GlobalComplIBStr));
    m_AlphaRefValue = 0x20;
    m_CachedTextureList.reserve(0x1000);
    m_UncachedTextureList.reserve(0x1000);
    CoInitialize(NULL);
    InitializeCriticalSection(&m_TextureManagerCriticalSection);
}

// FUNCTION: LS3DF 0x1006c1a0
// FUNCTION: LS3DF11 0x10069230
IGraph::~IGraph()
{
    if (m_InitIsOK)
        dbgPrintf("!! WARNING  IGraph was initialised, but not closed");
    ClipCursor(NULL);
    DeleteCriticalSection(&m_TextureManagerCriticalSection);
}

// FUNCTION: LS3DF 0x1006c1d0
// FUNCTION: LS3DF11 0x10069260
IShow *IGraph::CreateIShow()
{
    IShow *show = new IShow;
    if (!show)
        return NULL;
    return show;
}

// FUNCTION: LS3DF 0x1006c230
// FUNCTION: LS3DF11 0x100692c0
ITexture *IGraph::CreateITexture()
{
    ITexture *texture = new ITexture;
    if (!texture)
        return NULL;
    texture->m_UID = ++m_TextureUID;
    if (m_TextureUID >= 0x7fff)
        m_TextureUID = 0;
    return texture;
}

// Looks for the texture among the cached ones unless flags say otherwise, then creates it from the file found in
// the maps directories, or in Maps\.
// FUNCTION: LS3DF 0x1006c2c0
// FUNCTION: LS3DF11 0x10069350
LS3D_RESULT IGraph::CreateITexture(const char *name, const char *alpha_name, uint flags, ITexture **texture)
{
    *texture = NULL;
    if (alpha_name && *alpha_name)
        flags |= ITC_USE_ALPHA;
    if (!(flags & (ITC_UNCACHED | ITC_FROM_MEMORY))) {
        if (!name || !*name)
            return I3DERR_INVALIDPARAMS;
        for (int i = m_CachedTextureList.size(); i; ) {
            ITexture *t = m_CachedTextureList[--i];
            if (t->m_CreateFlags == flags && !strcmpi(t->m_pName, name) && (!(flags & ITC_USE_ALPHA) ||
                    !strcmpi(t->m_pAlphaName, alpha_name))) {
                t->m_RefCount++;
                *texture = t;
                return I3D_OK;
            }
        }
    }
    ITexture *tex = CreateITexture();
    if (!tex)
        return I3DERR_OUTOFMEM;
    C_string full_name;
    if (name && !(flags & ITC_FROM_MEMORY)) {
        full_name = m_SearchFullNameInList(&m_MapsList, name);
        if (!full_name.Size()) {
            full_name = "Maps\\";
            full_name += name;
        }
    }
    C_string full_alpha_name;
    if (alpha_name && strlen(alpha_name)) {
        full_alpha_name = m_SearchFullNameInList(&m_MapsList, alpha_name);
        if (!full_alpha_name.Size()) {
            full_alpha_name = "Maps\\";
            full_alpha_name += alpha_name;
        }
    }
    const char *alpha;
    if ((flags & ITC_USE_ALPHA) && full_alpha_name.Size() > 0)
        alpha = &full_alpha_name[0];
    else
        alpha = NULL;
    const char *fname;
    if (!(flags & ITC_FROM_MEMORY))
        fname = &full_name[0];
    else
        fname = name;
    LS3D_RESULT result = tex->Create(fname, alpha, flags, 0, 0, 0);
    if (result < 0) {
        tex->Release();
        *texture = NULL;
        return result;
    }
    *texture = tex;
    return I3D_OK;
}

// FUNCTION: LS3DF 0x1006c7c0
// FUNCTION: LS3DF11 0x10069850
bool IGraph::SetTexture(ITexture *texture)
{
    if (!texture)
        return m_pD3DDevice8->SetTexture(0, NULL) >= 0 ? true : false;
    IDirect3DTexture8 *d3d_texture = texture->m_pD3DTexture8;
    return m_pD3DDevice8->SetTexture(0, d3d_texture) >= 0 ? true : false;
}

// FUNCTION: LS3DF 0x1006c800
// FUNCTION: LS3DF11 0x10069890
void *IGraph::GetMainHWND()
{
    return m_MainHWnd;
}

// FUNCTION: LS3DF 0x1006c810
// FUNCTION: LS3DF11 0x100698a0
void *IGraph::GetChildHWND()
{
    return m_ChildHWnd;
}

// FUNCTION: LS3DF 0x1006c820
// FUNCTION: LS3DF11 0x100698b0
void IGraph::SetAppName(const char *name)
{
    if (strcmp(m_AppName, name)) {
        m_AppName = name;
        SetWindowTextA(m_MainHWnd, m_AppName);
    }
}

// FUNCTION: LS3DF 0x1006c8b0
// FUNCTION: LS3DF11 0x10069940
void IGraph::SetAppNameDebug(const char *format, ...)
{
    char text[252];
    vsprintf(text, format, (va_list)(&format + 1));
    SetAppName(text);
}

// FUNCTION: LS3DF 0x1006c8f0
// FUNCTION: LS3DF11 0x10069980
const char *IGraph::GetAppName()
{
    return m_AppName;
}

// FUNCTION: LS3DF 0x1006c910
// FUNCTION: LS3DF11 0x100699a0
bool IGraph::AddDlgHWND(void *hwnd)
{
    if (!hwnd)
        return false;
    m_DlgHWndList.push_back(hwnd);
    return true;
}

// FUNCTION: LS3DF 0x1006c9a0
// FUNCTION: LS3DF11 0x10069a30
bool IGraph::DeleteDlgHWND(void *hwnd)
{
    return m_DlgHWndList.fast_pop(hwnd);
}

// Hands the window messages on, unless a dialog takes them, and keeps the characters typed. While the engine
// sleeps, it waits for messages here.
// FUNCTION: LS3DF 0x1006ca40
// FUNCTION: LS3DF11 0x10069ad0
void IGraph::ProcessWinMessages()
{
    MSG msg;
    for (;;) {
        if (!PeekMessageA(&msg, NULL, 0, 0, PM_REMOVE)) {
            if (!m_Sleeping || m_DisableSleeping)
                return;
            Sleep(1);
            continue;
        }
        int i;
        for (i = 0; i < m_DlgHWndList.size(); i++) {
            if (IsDialogMessageA((HWND)m_DlgHWndList[i], &msg))
                break;
        }
        // lParam's bit 31, the transition state, is set when the key is released
        if (msg.message == WM_CHAR && !(msg.lParam & 0x80000000)) {
            for (int j = 1; j < IGRAPH_KEY_BUFFER_SIZE; j++) {
                if (!m_KeyBuffer[j]) {
                    m_KeyBuffer[j] = msg.wParam;
                    break;
                }
            }
        }
        if (m_KBInitFlags & KBINIT_WINMESSAGES) {
            if (msg.message == WM_KEYDOWN) {
                switch (msg.wParam) {
                case VK_LEFT:
                    m_KBLastKey = DIK_LEFT;
                    m_KBLastChar1 = 0;
                    break;
                case VK_RIGHT:
                    m_KBLastKey = DIK_RIGHT;
                    m_KBLastChar1 = 0;
                    break;
                case VK_UP:
                    m_KBLastKey = DIK_UP;
                    m_KBLastChar1 = 0;
                    break;
                case VK_DOWN:
                    m_KBLastKey = DIK_DOWN;
                    m_KBLastChar1 = 0;
                    break;
                }
            } else if (msg.message == WM_CHAR && !(msg.lParam & 0x80000000)) {
                switch (msg.wParam) {
                case '\b':
                    m_KBLastKey = DIK_BACK;
                    m_KBLastChar1 = '\b';
                    break;
                case '\t':
                    m_KBLastKey = DIK_TAB;
                    m_KBLastChar1 = '\t';
                    break;
                case '\x1b':
                    m_KBLastKey = DIK_ESCAPE;
                    m_KBLastChar1 = '\x1b';
                    break;
                default:
                    int vk = VkKeyScanA((char)msg.wParam);
                    // -1: no key types the character
                    if ((vk & 0xffff) == 0xffff) {
                        m_KBLastKey = 0;
                        m_KBLastChar1 = 0;
                    } else {
                        // 0: the virtual key's scan code, which is its DIK_* code
                        m_KBLastKey = MapVirtualKeyA(vk & 0xff, 0);
                        m_KBLastChar1 = msg.wParam;
                    }
                }
            }
        }
        if (i == m_DlgHWndList.size()) {
            TranslateMessage(&msg);
            DispatchMessageA(&msg);
        }
    }
}

// FUNCTION: LS3DF 0x1006cc50
// FUNCTION: LS3DF11 0x10069ce0
void IGraph::Clear(uint color, float z, uint flags)
{
    uint d3d_flags = 0;
    if (flags & D3DCLEAR_TARGET)
        d3d_flags = D3DCLEAR_TARGET;
    if (flags & D3DCLEAR_ZBUFFER)
        d3d_flags |= D3DCLEAR_ZBUFFER;
    if (m_HardwareCaps & HWCAPS_STENCIL)
        d3d_flags |= D3DCLEAR_STENCIL;
    m_pD3DDevice8->Clear(0, NULL, d3d_flags, color, z, 0);
}

// FUNCTION: LS3DF 0x1006cca0
// FUNCTION: LS3DF11 0x10069d30
void IGraph::ResetRenderProps()
{
    m_pD3DDevice8->ApplyStateBlock(m_StateBlock);
    m_CurrCullState = D3DCULL_CCW;
    m_CullMode = D3DCULL_CCW;
    m_CurrFogState = 0;
    m_CurrFogType = 0;
    m_CurrFogEnd = 300.0f;
    m_CurrFogStart = 0.0f;
    m_CurrFogColor = 0xffffffff;
    m_CurrClipState = 1;
    m_CurrAlphaState = ALPHASTATE_NONE;
    m_CurrBlendState = BLENDSTATE_ALPHA;
    m_CurrColorOp = D3DTOP_MODULATE;
    m_CurrAlphaOp = D3DTOP_MODULATE;
    m_CurrColorOp1 = D3DTOP_DISABLE;
    m_CurrColorOp2 = D3DTOP_DISABLE;
    m_CurrZBias = 0;
    m_CurrZCompare = ZFUNC_LESSEQUAL;
    m_CurrAddressU = D3DTADDRESS_WRAP;
    m_CurrAddressV = D3DTADDRESS_WRAP;
    m_CurrVertexFormat = VF_LVERTEX;
}

// FUNCTION: LS3DF 0x1006cd40
// FUNCTION: LS3DF11 0x10069dd0
void IGraph::SetState(DX_STATE state, uint value)
{
    switch (state) {
    case DXS_ALPHA:
        if (m_CurrAlphaState == value)
            break;
        m_CurrAlphaState = value;
        switch (value) {
        case ALPHASTATE_NONE:
            m_pD3DDevice8->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
            m_pD3DDevice8->SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
            break;
        case ALPHASTATE_BLEND:
            m_pD3DDevice8->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
            m_pD3DDevice8->SetRenderState(D3DRS_ALPHATESTENABLE, TRUE);
            m_pD3DDevice8->SetRenderState(D3DRS_ALPHAREF, 1);
            break;
        case ALPHASTATE_TEST:
            m_pD3DDevice8->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
            m_pD3DDevice8->SetRenderState(D3DRS_ALPHATESTENABLE, TRUE);
            m_pD3DDevice8->SetRenderState(D3DRS_ALPHAREF, m_AlphaRefValue);
            break;
        case ALPHASTATE_BLEND_ALL:
            m_pD3DDevice8->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
            m_pD3DDevice8->SetRenderState(D3DRS_ALPHATESTENABLE, TRUE);
            m_pD3DDevice8->SetRenderState(D3DRS_ALPHAREF, 0);
            break;
        }
        break;
    case DXS_BLEND:
        if (m_CurrBlendState == value)
            break;
        m_CurrBlendState = value;
        switch (value) {
        case BLENDSTATE_ALPHA:
            m_pD3DDevice8->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
            m_pD3DDevice8->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
            break;
        case BLENDSTATE_ADD_ALPHA:
            m_pD3DDevice8->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
            m_pD3DDevice8->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_ONE);
            break;
        case BLENDSTATE_ADD:
            m_pD3DDevice8->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_ONE);
            m_pD3DDevice8->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_ONE);
            break;
        case BLENDSTATE_MODULATE:
            m_pD3DDevice8->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_DESTCOLOR);
            m_pD3DDevice8->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_ZERO);
            break;
        case BLENDSTATE_MODULATE2X:
            m_pD3DDevice8->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_DESTCOLOR);
            m_pD3DDevice8->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_SRCCOLOR);
            break;
        }
        break;
    case DXS_CLIPPING:
        if (m_CurrClipState == value)
            break;
        m_CurrClipState = value;
        if (value == 1)
            m_pD3DDevice8->SetRenderState(D3DRS_CLIPPING, TRUE);
        else
            m_pD3DDevice8->SetRenderState(D3DRS_CLIPPING, FALSE);
        break;
    case DXS_CULL:
        if (m_CurrCullState == value)
            break;
        m_CurrCullState = (D3DCULL)value;
        if (value == D3DCULL_CCW)
            m_pD3DDevice8->SetRenderState(D3DRS_CULLMODE, m_CullMode);
        else
            m_pD3DDevice8->SetRenderState(D3DRS_CULLMODE, value);
        break;
    case DXS_COLOROP:
        if (m_CurrColorOp == value)
            break;
        m_CurrColorOp = (D3DTEXTUREOP)value;
        m_pD3DDevice8->SetTextureStageState(0, D3DTSS_COLOROP, value);
        break;
    case DXS_COLOROP1:
        if (m_CurrColorOp1 == value)
            break;
        m_CurrColorOp1 = (D3DTEXTUREOP)value;
        m_pD3DDevice8->SetTextureStageState(1, D3DTSS_COLOROP, value);
        break;
    case DXS_COLOROP2:
        if (m_CurrColorOp2 == value)
            break;
        m_CurrColorOp2 = (D3DTEXTUREOP)value;
        m_pD3DDevice8->SetTextureStageState(2, D3DTSS_COLOROP, value);
        break;
    case DXS_ALPHAOP:
        if (m_CurrAlphaOp == value)
            break;
        m_CurrAlphaOp = (D3DTEXTUREOP)value;
        m_pD3DDevice8->SetTextureStageState(0, D3DTSS_ALPHAOP, value);
        break;
    case DXS_ZBIAS:
        if (m_CurrZBias == value)
            break;
        m_CurrZBias = value;
        m_pD3DDevice8->SetRenderState(D3DRS_ZBIAS, value);
        break;
    case DXS_ADDRESSU:
        if (m_CurrAddressU == value)
            break;
        m_CurrAddressU = (D3DTEXTUREADDRESS)value;
        m_pD3DDevice8->SetTextureStageState(0, D3DTSS_ADDRESSU, value);
        break;
    // The original sets the u address here too
    case DXS_ADDRESSV:
        if (m_CurrAddressV == value)
            break;
        m_CurrAddressV = (D3DTEXTUREADDRESS)value;
        m_pD3DDevice8->SetTextureStageState(0, D3DTSS_ADDRESSU, value);
        break;
    case DXS_ALPHAREF:
        m_AlphaRefValue = value;
        m_pD3DDevice8->SetRenderState(D3DRS_ALPHAREF, value);
        break;
    case DXS_ZFUNC:
        if (m_CurrZCompare == value)
            break;
        m_CurrZCompare = value;
        m_pD3DDevice8->SetRenderState(D3DRS_ZFUNC, value ? D3DCMP_LESSEQUAL : D3DCMP_ALWAYS);
        break;
    case DXS_ZWRITE:
        m_pD3DDevice8->SetRenderState(D3DRS_ZWRITEENABLE, value != 0);
        break;
    case DXS_ZENABLE:
        m_pD3DDevice8->SetRenderState(D3DRS_ZENABLE, value ? ZBufferEnable : D3DZB_FALSE);
        break;
    case DXS_CLAMP:
        if (!value) {
            m_pD3DDevice8->SetTextureStageState(0, D3DTSS_ADDRESSU, D3DTADDRESS_WRAP);
            m_pD3DDevice8->SetTextureStageState(0, D3DTSS_ADDRESSV, D3DTADDRESS_WRAP);
        } else {
            m_pD3DDevice8->SetTextureStageState(0, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
            m_pD3DDevice8->SetTextureStageState(0, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
        }
        break;
    case DXS_FOG:
        if (!value) {
            m_pD3DDevice8->SetRenderState(D3DRS_FOGENABLE, FALSE);
            m_CurrFogState = 0;
        } else {
            m_pD3DDevice8->SetRenderState(D3DRS_FOGENABLE, TRUE);
            m_CurrFogState = 1;
        }
        break;
    }
}

// FUNCTION: LS3DF 0x1006d350
// FUNCTION: LS3DF11 0x1006a3e0
uint IGraph::GetState(DX_STATE state)
{
    DWORD value;
    switch (state) {
    case DXS_ALPHA:
        return m_CurrAlphaState;
    case DXS_BLEND:
        return m_CurrBlendState;
    case DXS_CLIPPING:
        return m_CurrClipState;
    case DXS_CULL:
        return m_CurrCullState;
    case DXS_COLOROP:
        return m_CurrColorOp;
    case DXS_COLOROP1:
        return m_CurrColorOp1;
    case DXS_COLOROP2:
        return m_CurrColorOp2;
    case DXS_ALPHAOP:
        return m_CurrAlphaOp;
    case DXS_ZBIAS:
        return m_CurrZBias;
    case DXS_ADDRESSU:
        return m_CurrAddressU;
    case DXS_ADDRESSV:
        return m_CurrAddressU;
    case DXS_ALPHAREF:
        return m_AlphaRefValue;
    case DXS_FOG:
        return m_CurrFogState;
    case DXS_ZFUNC:
        return m_CurrZCompare;
    case DXS_ZWRITE:
        m_pD3DDevice8->GetRenderState(D3DRS_ZWRITEENABLE, &value);
        return value;
    case DXS_ZENABLE:
        m_pD3DDevice8->GetRenderState(D3DRS_ZENABLE, &value);
        return value;
    }
    return (uint)-1;
}

// FUNCTION: LS3DF 0x1006d450
// FUNCTION: LS3DF11 0x1006a4e0
void IGraph::SetWorldMatrix(const S_matrix &m)
{
    m_pD3DDevice8->SetTransform(D3DTS_WORLD, (const D3DMATRIX *)&m);
}

// FUNCTION: LS3DF 0x1006d470
// FUNCTION: LS3DF11 0x1006a500
void IGraph::BeginScene()
{
    if (m_SceneBegun)
        return;
    m_SceneBegun = true;
    m_pD3DDevice8->BeginScene();
}

// FUNCTION: LS3DF 0x1006d4a0
// FUNCTION: LS3DF11 0x1006a530
void IGraph::EndScene()
{
    m_SceneBegun = false;
    m_pD3DDevice8->EndScene();
}

// Shows the frame, after the frame rate if it is on. A lost device is waited for and reset.
// FUNCTION: LS3DF 0x1006d4c0
// FUNCTION: LS3DF11 0x1006a550
void IGraph::Present()
{
    UpdateAllTerminatedBuffs();
    if (m_ShowFPS) {
        m_FPSCounter++;
        if ((int)(timeGetTime() - m_FPSTimer) >= 1000) {
            m_FPSTimer = timeGetTime();
            m_FPSResult = m_FPSCounter;
            m_FPSCounter = 0;
        }
        m_pD3DDevice8->BeginScene();
        char text[50];
        sprintf(text, "%i", m_FPSResult);
        pI3DDriver->DrawText2D(0, 0, text, 0, 1.0f);
        m_pD3DDevice8->EndScene();
    }
    if (m_InitDesc.flags & IGRAPH_RENDER_THREAD) {
        EnterCriticalSection(&m_TextureManagerCriticalSection);
        m_FrameCounter++;
        LeaveCriticalSection(&m_TextureManagerCriticalSection);
    }
    Sleep(0);
    HRESULT hr = m_pD3DDevice8->Present(NULL, NULL, NULL, NULL);
    while (hr == D3DERR_DEVICELOST) {
        dbgPrintf("DEVICE LOST - 0");
        do {
            Sleep(250);
            ProcessWinMessages();
            hr = m_pD3DDevice8->TestCooperativeLevel();
        } while (hr != D3DERR_DEVICENOTRESET);
        dbgPrintf("DEVICE LOST - 1");
        if (ResetDevice(true) < 0)
            hr = D3DERR_DEVICELOST;
        else if (m_InitDesc.flags & IGRAPH_RENDER_THREAD)
            RestoreManagedTextures(m_InitDesc.flags);
        dbgPrintf("DEVICE LOST - 2");
    }
}

// FUNCTION: LS3DF 0x1006d640
// FUNCTION: LS3DF11 0x1006a6d0
LS3D_RESULT IGraph::DrawPrimitiveList(PRIMITIVE_TYPE type, uint num_prims, const void *verts, LS3D_STREAM_TYPE stream)
{
    if (!num_prims)
        return I3D_OK;
    D3DPRIMITIVETYPE d3d_type;
    switch (type) {
    case PT_POINTLIST:
        d3d_type = D3DPT_POINTLIST;
        break;
    case PT_LINELIST:
        d3d_type = D3DPT_LINELIST;
        break;
    case PT_LINESTRIP:
        d3d_type = D3DPT_LINESTRIP;
        break;
    case PT_TRIANGLELIST:
        d3d_type = D3DPT_TRIANGLELIST;
        break;
    case PT_TRIANGLESTRIP:
        d3d_type = D3DPT_TRIANGLESTRIP;
        break;
    case PT_TRIANGLEFAN:
        d3d_type = D3DPT_TRIANGLEFAN;
        break;
    case PT_POINTSPRITE:
        d3d_type = D3DPT_POINTLIST;
        break;
    default:
        return I3DERR_INVALIDPARAMS;
    }
    uint stride;
    switch (stream) {
    case LS3D_STREAM_LVERTEX:
        if (m_CurrVertexFormat) {
            m_CurrVertexFormat = VF_LVERTEX;
            m_pD3DDevice8->SetVertexShader(m_LVertexVS);
        }
        stride = sizeof(LVERTEX);
        break;
    case LS3D_STREAM_TLVERTEX:
        if (m_CurrVertexFormat != VF_TLVERTEX) {
            m_CurrVertexFormat = VF_TLVERTEX;
            m_pD3DDevice8->SetVertexShader(D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_SPECULAR | D3DFVF_TEX1);
        }
        stride = sizeof(LS3D_TLVERTEX);
        break;
    default:
        return I3DERR_INVALIDPARAMS;
    }
    return m_pD3DDevice8->DrawPrimitiveUP(d3d_type, num_prims, verts, stride) >= 0 ? I3D_OK : I3DERR_GENERIC;
}

// Transformed vertices are drawn from memory, the others through IGraph's dynamic buffers if the hardware has them
// (HWCAPS_HWTL)
// FUNCTION: LS3DF 0x1006d750
// FUNCTION: LS3DF11 0x1006a7e0
LS3D_RESULT IGraph::DrawIndexedPrimitiveList(PRIMITIVE_TYPE type, uint num_verts, const void *indices, uint num_prims,
    const void *verts, LS3D_STREAM_TYPE stream)
{
    if (!num_prims)
        return I3D_OK;
    D3DPRIMITIVETYPE d3d_type;
    switch (type) {
    case PT_POINTLIST:
        d3d_type = D3DPT_POINTLIST;
        break;
    case PT_LINELIST:
        d3d_type = D3DPT_LINELIST;
        break;
    case PT_LINESTRIP:
        d3d_type = D3DPT_LINESTRIP;
        break;
    case PT_TRIANGLELIST:
        d3d_type = D3DPT_TRIANGLELIST;
        break;
    case PT_TRIANGLESTRIP:
        d3d_type = D3DPT_TRIANGLESTRIP;
        break;
    case PT_TRIANGLEFAN:
        d3d_type = D3DPT_TRIANGLEFAN;
        break;
    case PT_POINTSPRITE:
        d3d_type = D3DPT_POINTLIST;
        break;
    default:
        return I3DERR_INVALIDPARAMS;
    }
    uint stride;
    switch (stream) {
    case LS3D_STREAM_LVERTEX:
        if (m_HardwareCaps & HWCAPS_HWTL) {
            // LVERTEXs, 16-bit indices
            BYTE *vb_data, *ib_data;
            if (m_CurrVertexPos + num_verts < IGRAPH_VB_SIZE)
                m_GlobalComplVBStr.vb->Lock((m_CurrVertexPos + m_GlobalComplVBStr.base) * sizeof(LVERTEX), num_verts * sizeof(LVERTEX), &vb_data,
                    D3DLOCK_NOOVERWRITE);
            else {
                m_GlobalComplVBStr.vb->Lock(m_GlobalComplVBStr.base * sizeof(LVERTEX), num_verts * sizeof(LVERTEX), &vb_data, D3DLOCK_DISCARD);
                m_CurrVertexPos = 0;
            }
            memcpy(vb_data, verts, num_verts * sizeof(LVERTEX));
            m_GlobalComplVBStr.vb->Unlock();
            if (m_CurrIndexPosition + num_prims * 3 < IGRAPH_IB_SIZE)
                m_GlobalComplIBStr.ib->Lock((m_GlobalComplIBStr.base + m_CurrIndexPosition) * sizeof(ushort), num_prims * 3 * sizeof(ushort), &ib_data,
                    D3DLOCK_NOOVERWRITE);
            else {
                m_GlobalComplIBStr.ib->Lock(m_GlobalComplIBStr.base * sizeof(ushort), num_prims * 3 * sizeof(ushort), &ib_data, D3DLOCK_DISCARD);
                m_CurrIndexPosition = 0;
            }
            memcpy(ib_data, indices, num_prims * 3 * sizeof(ushort));
            m_GlobalComplIBStr.ib->Unlock();
            if (m_CurrVertexFormat) {
                m_CurrVertexFormat = VF_LVERTEX;
                m_pD3DDevice8->SetVertexShader(m_LVertexVS);
            }
            m_pD3DDevice8->SetStreamSource(0, m_GlobalComplVBStr.vb, sizeof(LVERTEX));
            m_pD3DDevice8->SetIndices(m_GlobalComplIBStr.ib, m_GlobalComplVBStr.base + m_CurrVertexPos);
            m_pD3DDevice8->DrawIndexedPrimitive(d3d_type, 0, num_verts, m_GlobalComplIBStr.base + m_CurrIndexPosition, num_prims);
            if (m_CurrVertexPos + num_verts < IGRAPH_VB_SIZE)
                m_CurrVertexPos += num_verts;
            if (m_CurrIndexPosition + num_prims * 3 < IGRAPH_IB_SIZE)
                m_CurrIndexPosition += num_prims * 3;
            return I3D_OK;
        }
        if (m_CurrVertexFormat) {
            m_CurrVertexFormat = VF_LVERTEX;
            m_pD3DDevice8->SetVertexShader(m_LVertexVS);
        }
        stride = sizeof(LVERTEX);
        break;
    case LS3D_STREAM_TLVERTEX:
        if (m_CurrVertexFormat != VF_TLVERTEX) {
            m_CurrVertexFormat = VF_TLVERTEX;
            m_pD3DDevice8->SetVertexShader(D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_SPECULAR | D3DFVF_TEX1);
        }
        stride = sizeof(LS3D_TLVERTEX);
        break;
    default:
        return I3DERR_INVALIDPARAMS;
    }
    return m_pD3DDevice8->DrawIndexedPrimitiveUP(d3d_type, 0, num_verts, num_prims, indices, D3DFMT_INDEX16, verts,
        stride) >= 0 ? I3D_OK : I3DERR_GENERIC;
}

// The engine's window. While it is inactive or minimized, the engine sleeps (IGRAPH_SLEEP): it adds " ..zzZZ" to the
// title and suspends the game's render thread. The loop that gives the I3D driver its render states again is written
// out at each place, as in ResetDevice: as an inline helper it costs WindowProc the budget for its last copy, which
// the original inlines (and the source it adds puts the zero vector's $E after WindowProc, the original's place).
// FUNCTION: LS3DF 0x1006da60
// FUNCTION: LS3DF11 0x1006aaf0
LRESULT CALLBACK WindowProc(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam)
{
    switch (msg) {
    case WM_DESTROY:
        PostQuitMessage(0);
        break;
    case WM_CLOSE:
        pGlobalIGraph->Close();
        exit(0);
    case WM_ACTIVATE: {
        if (m_DisableSleeping) {
            if (m_Sleeping) {
                pGlobalIGraph->SetAppName(m_OldAppName);
                m_Sleeping = false;
                if (m_pD3DDevice8)
                    for (int i = 0; i < RS_LAST; i++) {
                        int value = renderState[i];
                        renderState[i] = -1;
                        pI3DDriver->SetState((I3D_RENDERSTATE)i, value);
                    }
                if (m_hTextureManager)
                    ResumeThread(m_hTextureManager);
            }
            break;
        }
        // A local: the original shifts wparam before it tests the flag. LOWORD is tested as a word where it is used.
        BOOL minimized = HIWORD(wparam);
        if (m_InitDesc.flags & IGRAPH_SLEEP) {
            if (minimized) {
                if (!m_Sleeping) {
                    m_OldAppName = m_AppName;
                    C_string name = m_AppName + " ..zzZZ";
                    pGlobalIGraph->SetAppName(name);
                    m_Sleeping = true;
                    if (m_hTextureManager)
                        SuspendThread(m_hTextureManager);
                }
            } else if (m_Sleeping) {
                if (LOWORD(wparam)) {
                    pGlobalIGraph->SetAppName(m_OldAppName);
                    m_Sleeping = false;
                    if (m_pD3DDevice8)
                        for (int i = 0; i < RS_LAST; i++) {
                            int value = renderState[i];
                            renderState[i] = -1;
                            pI3DDriver->SetState((I3D_RENDERSTATE)i, value);
                        }
                    if (m_hTextureManager)
                        ResumeThread(m_hTextureManager);
                }
            } else if (!LOWORD(wparam)) {
                HWND foreground = GetForegroundWindow();
                if (!IsChild(m_MainHWnd, foreground) && m_MainHWnd != foreground) {
                    m_OldAppName = m_AppName;
                    C_string name = m_AppName + " ..zzZZ";
                    pGlobalIGraph->SetAppName(name);
                    m_Sleeping = true;
                    if (m_hTextureManager)
                        SuspendThread(m_hTextureManager);
                }
            }
        } else if (m_Sleeping) {
            pGlobalIGraph->SetAppName(m_OldAppName);
            m_Sleeping = false;
            if (m_pD3DDevice8 && I3DIsInit)
                for (int i = 0; i < RS_LAST; i++) {
                    int value = renderState[i];
                    renderState[i] = -1;
                    pI3DDriver->SetState((I3D_RENDERSTATE)i, value);
                }
            if (m_hTextureManager)
                ResumeThread(m_hTextureManager);
        } else if (m_pD3DDevice8 && I3DIsInit)
            for (int i = 0; i < RS_LAST; i++) {
                int value = renderState[i];
                renderState[i] = -1;
                pI3DDriver->SetState((I3D_RENDERSTATE)i, value);
            }
        break;
    }
    case WM_ERASEBKGND:
        return 0;
    case WM_SYSKEYDOWN:
    case WM_SYSKEYUP:
        // lParam's bit 29, the context code: Alt is down
        if (wparam == VK_F10 || (lparam & 0x20000000))
            return 1;
        break;
    case WM_SYSCOMMAND:
        // The system uses the low four bits
        if ((wparam & 0xfff0) == SC_SCREENSAVE || (wparam & 0xfff0) == SC_MONITORPOWER)
            return 1;
        break;
    }
    return DefWindowProcA(hwnd, msg, wparam, lparam);
}

// The cases are in the original's order, which isn't the enum's
// FUNCTION: LS3DF 0x1006ded0
// FUNCTION: LS3DF11 0x1006af60
const char *IGraph::GetFormatName(D3DFORMAT format) const
{
    switch (format) {
    case D3DFMT_UNKNOWN:
        return "D3DFMT_UNKNOWN";
    case D3DFMT_R8G8B8:
        return "D3DFMT_R8G8B8";
    case D3DFMT_R3G3B2:
        return "D3DFMT_R3G3B2";
    case D3DFMT_A8R3G3B2:
        return "D3DFMT_A8R3G3B2";
    case D3DFMT_X4R4G4B4:
        return "D3DFMT_X4R4G4B4";
    case D3DFMT_A8P8:
        return "D3DFMT_A8P8";
    case D3DFMT_A4L4:
        return "D3DFMT_A4L4";
    case D3DFMT_X8L8V8U8:
        return "D3DFMT_X8L8V8U8";
    case D3DFMT_A8R8G8B8:
        return "D3DFMT_A8R8G8B8";
    case D3DFMT_X8R8G8B8:
        return "D3DFMT_X8R8G8B8";
    case D3DFMT_R5G6B5:
        return "D3DFMT_R5G6B5";
    case D3DFMT_X1R5G5B5:
        return "D3DFMT_X1R5G5B5";
    case D3DFMT_A1R5G5B5:
        return "D3DFMT_A1R5G5B5";
    case D3DFMT_A4R4G4B4:
        return "D3DFMT_A4R4G4B4";
    case D3DFMT_A8:
        return "D3DFMT_A8";
    case D3DFMT_P8:
        return "D3DFMT_P8";
    case D3DFMT_L8:
        return "D3DFMT_L8";
    case D3DFMT_A8L8:
        return "D3DFMT_A8L8";
    case D3DFMT_V8U8:
        return "D3DFMT_V8U8";
    case D3DFMT_L6V5U5:
        return "D3DFMT_L6V5U5";
    case D3DFMT_Q8W8V8U8:
        return "D3DFMT_Q8W8V8U8";
    case D3DFMT_W11V11U10:
        return "D3DFMT_W11V11U10";
    case D3DFMT_D32:
        return "D3DFMT_D32";
    case D3DFMT_D15S1:
        return "D3DFMT_D15S1";
    case D3DFMT_D16_LOCKABLE:
        return "D3DFMT_D16_LOCKABLE";
    case D3DFMT_D24X8:
        return "D3DFMT_D24X8";
    case D3DFMT_D24X4S4:
        return "D3DFMT_D24X4S4";
    case D3DFMT_V16U16:
        return "D3DFMT_V16U16";
    case D3DFMT_D24S8:
        return "D3DFMT_D24S8";
    case D3DFMT_D16:
        return "D3DFMT_D16";
    case D3DFMT_VERTEXDATA:
        return "D3DFMT_VERTEXDATA";
    case D3DFMT_INDEX16:
        return "D3DFMT_INDEX16";
    case D3DFMT_DXT1:
        return "D3DFMT_DXT1";
    case D3DFMT_INDEX32:
        return "D3DFMT_INDEX32";
    case D3DFMT_DXT2:
        return "D3DFMT_DXT2";
    case D3DFMT_YUY2:
        return "D3DFMT_YUY2";
    case D3DFMT_DXT3:
        return "D3DFMT_DXT3";
    case D3DFMT_DXT5:
        return "D3DFMT_DXT5";
    case D3DFMT_DXT4:
        return "D3DFMT_DXT4";
    case D3DFMT_UYVY:
        return "D3DFMT_UYVY";
    case D3DFMT_FORCE_DWORD:
        return "D3DFMT_FORCE_DWORD";
    }
    return "UNSUPPORTED_FORMAT";
}

// qsort's comparison of the display modes: by width, then height, then format descending
// FUNCTION: LS3DF 0x1006fdc0
// FUNCTION: LS3DF11 0x1006ce50
static int __cdecl SortModesCallback(const void *a, const void *b)
{
    const D3DDISPLAYMODE *m1 = (const D3DDISPLAYMODE *)a, *m2 = (const D3DDISPLAYMODE *)b;
    if (m1->Width < m2->Width)
        return -1;
    if (m1->Width > m2->Width)
        return 1;
    if (m1->Height < m2->Height)
        return -1;
    if (m1->Height > m2->Height)
        return 1;
    if ((int)m1->Format > (int)m2->Format)
        return -1;
    return (int)m1->Format < (int)m2->Format;
}

// A float's bits, for SetRenderState
static DWORD F2DW(float f)
{
    return *(DWORD *)&f;
}

// Logs a failed DirectX call. The original gives __FILE__ and __LINE__, which our build can't reproduce, so the file
// is the original's path and the line is passed in.
#define DX_ERROR(hr, line) dbgPrintf("!! Error detected: %s, File: %s, Line: %i !!", DXGetErrorString8(hr), \
    "C:\\MyProjects\\engine8\\IGraph\\IGraph.cpp", line)

// The DirectX 8 SDK sample's checks (PS2 names), external functions: Init inlines them and the linker drops their
// copies.
BOOL IsDepthFormatOk(D3DFORMAT depth_format, D3DFORMAT adapter_format, D3DFORMAT back_buffer_format)
{
    if (FAILED(m_pD3D8->CheckDeviceFormat(m_InitDesc.adapter, m_D3DDevType, adapter_format,
            D3DUSAGE_DEPTHSTENCIL, D3DRTYPE_SURFACE, depth_format)))
        return FALSE;
    return SUCCEEDED(m_pD3D8->CheckDepthStencilMatch(m_InitDesc.adapter, m_D3DDevType, adapter_format,
        back_buffer_format, depth_format));
}

BOOL IsTextureFormatOk(D3DFORMAT texture_format, D3DFORMAT adapter_format)
{
    return SUCCEEDED(m_pD3D8->CheckDeviceFormat(m_InitDesc.adapter, m_D3DDevType, adapter_format, 0,
        D3DRTYPE_TEXTURE, texture_format));
}

// Frees what a lost device has to give up, resets the device (unless only the shaders and states are wanted again)
// and creates IGraph's vertex shaders and the default render states again
// FUNCTION: LS3DF 0x1006e1a0
// FUNCTION: LS3DF11 0x1006b230
LS3D_RESULT ResetDevice(bool reset)
{
    if (m_StateBlock)
        m_pD3DDevice8->DeleteStateBlock(m_StateBlock);
    cVBMan.m_FreeAllVRAMVBuffers();
    cIBMan.m_FreeAllVRAMIBuffers();
    if (m_InitDesc.flags & IGRAPH_RENDER_THREAD)
        ReleaseAllManagedTextures();
    HRESULT hr;
    if (reset) {
        hr = m_pD3DDevice8->Reset(&m_D3DPresentParams);
        if (FAILED(hr)) {
            DX_ERROR(hr, 1644);
            return I3DERR_GENERIC;
        }
        if ((m_HardwareCaps & HWCAPS_HWTL) && !m_GlobalComplVBStr.vb) {
            if (!cVBMan.m_Alloc(D3DFVF_XYZ | D3DFVF_DIFFUSE | D3DFVF_TEX1, D3DUSAGE_DYNAMIC | D3DUSAGE_WRITEONLY,
                    sizeof(LVERTEX), IGRAPH_VB_SIZE, m_GlobalComplVBStr, VF_LVERTEX, false))
                dbgPrintf("Error creating Global Vertex Buffer !");
            if (!cIBMan.m_Alloc(D3DUSAGE_DYNAMIC | D3DUSAGE_WRITEONLY, IGRAPH_IB_SIZE, m_GlobalComplIBStr))
                dbgPrintf("Error creating Global Index Buffer !");
        }
        if (m_pD3DDevice8)
            for (int i = 0; i < RS_LAST; i++) {
                int value = renderState[i];
                renderState[i] = -1;
                pI3DDriver->SetState((I3D_RENDERSTATE)i, value);
            }
    }
    DWORD decl[] = {D3DVSD_STREAM(0), D3DVSD_REG(D3DVSDE_POSITION, D3DVSDT_FLOAT3), D3DVSD_END()};
    hr = m_pD3DDevice8->CreateVertexShader(decl, NULL, &m_VertexVS, D3DUSAGE_SOFTWAREPROCESSING);
    if (FAILED(hr)) {
        DX_ERROR(hr, 1688);
        return I3DERR_GENERIC;
    }
    DWORD ldecl[] = {D3DVSD_STREAM(0), D3DVSD_REG(D3DVSDE_POSITION, D3DVSDT_FLOAT3),
        D3DVSD_REG(D3DVSDE_DIFFUSE, D3DVSDT_D3DCOLOR), D3DVSD_REG(D3DVSDE_TEXCOORD0, D3DVSDT_FLOAT2), D3DVSD_END()};
    hr = m_pD3DDevice8->CreateVertexShader(ldecl, NULL, &m_LVertexVS,
        m_HardwareCaps & HWCAPS_HWTL ? 0 : D3DUSAGE_SOFTWAREPROCESSING);
    if (FAILED(hr)) {
        DX_ERROR(hr, 1697);
        return I3DERR_GENERIC;
    }
    DWORD l2decl[] = {D3DVSD_STREAM(0), D3DVSD_REG(D3DVSDE_POSITION, D3DVSDT_FLOAT3),
        D3DVSD_REG(D3DVSDE_DIFFUSE, D3DVSDT_D3DCOLOR), D3DVSD_REG(D3DVSDE_TEXCOORD0, D3DVSDT_FLOAT2),
        D3DVSD_REG(D3DVSDE_TEXCOORD1, D3DVSDT_FLOAT2), D3DVSD_END()};
    hr = m_pD3DDevice8->CreateVertexShader(l2decl, NULL, &m_LVertex2VS,
        m_HardwareCaps & HWCAPS_HWTL ? 0 : D3DUSAGE_SOFTWAREPROCESSING);
    if (FAILED(hr)) {
        DX_ERROR(hr, 1707);
        return I3DERR_GENERIC;
    }
    m_pD3DDevice8->BeginStateBlock();
    m_pD3DDevice8->SetRenderState(D3DRS_TEXTUREFACTOR, 0xff00ffff);
    m_pD3DDevice8->SetRenderState(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
    m_pD3DDevice8->SetRenderState(D3DRS_FOGENABLE, FALSE);
    m_pD3DDevice8->SetRenderState(D3DRS_FOGEND, F2DW(300.0f));
    m_pD3DDevice8->SetRenderState(D3DRS_FOGSTART, F2DW(0.0f));
    m_pD3DDevice8->SetRenderState(D3DRS_FOGCOLOR, 0xffffffff);
    m_pD3DDevice8->SetRenderState(m_HardwareCaps & HWCAPS_TABLEFOG ? D3DRS_FOGTABLEMODE : D3DRS_FOGVERTEXMODE,
        D3DFOG_LINEAR);
    m_pD3DDevice8->SetRenderState(D3DRS_CLIPPING, TRUE);
    m_pD3DDevice8->SetRenderState(D3DRS_CULLMODE, D3DCULL_CCW);
    m_pD3DDevice8->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
    m_pD3DDevice8->SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
    m_pD3DDevice8->SetRenderState(D3DRS_ALPHAFUNC, D3DCMP_GREATEREQUAL);
    m_pD3DDevice8->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
    m_pD3DDevice8->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
    m_pD3DDevice8->SetTextureStageState(0, D3DTSS_TEXCOORDINDEX, 0);
    m_pD3DDevice8->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
    m_pD3DDevice8->SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
    m_pD3DDevice8->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE);
    m_pD3DDevice8->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
    m_pD3DDevice8->SetTextureStageState(0, D3DTSS_ALPHAARG2, D3DTA_DIFFUSE);
    m_pD3DDevice8->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_MODULATE);
    m_pD3DDevice8->SetTextureStageState(1, D3DTSS_TEXCOORDINDEX, 1);
    m_pD3DDevice8->SetTextureStageState(1, D3DTSS_COLORARG1, D3DTA_TEXTURE);
    m_pD3DDevice8->SetTextureStageState(1, D3DTSS_COLORARG2, D3DTA_CURRENT);
    m_pD3DDevice8->SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);
    m_pD3DDevice8->SetTextureStageState(1, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
    m_pD3DDevice8->SetTextureStageState(1, D3DTSS_ALPHAARG2, D3DTA_CURRENT);
    m_pD3DDevice8->SetTextureStageState(1, D3DTSS_ALPHAOP, D3DTOP_MODULATE);
    m_pD3DDevice8->SetRenderState(D3DRS_ZBIAS, 0);
    m_pD3DDevice8->SetRenderState(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
    m_pD3DDevice8->SetTextureStageState(0, D3DTSS_ADDRESSU, D3DTADDRESS_WRAP);
    m_pD3DDevice8->SetTextureStageState(0, D3DTSS_ADDRESSV, D3DTADDRESS_WRAP);
    m_pD3DDevice8->SetTextureStageState(1, D3DTSS_ADDRESSU, D3DTADDRESS_WRAP);
    m_pD3DDevice8->SetTextureStageState(1, D3DTSS_ADDRESSV, D3DTADDRESS_WRAP);
    m_pD3DDevice8->SetRenderState(D3DRS_LIGHTING, FALSE);
    m_pD3DDevice8->SetRenderState(D3DRS_NORMALIZENORMALS, FALSE);
    m_pD3DDevice8->SetRenderState(D3DRS_SPECULARENABLE, FALSE);
    m_pD3DDevice8->SetRenderState(D3DRS_COLORVERTEX, TRUE);
    m_pD3DDevice8->SetRenderState(D3DRS_SHADEMODE, D3DSHADE_GOURAUD);
    m_pD3DDevice8->SetRenderState(D3DRS_STENCILENABLE, FALSE);
    m_pD3DDevice8->SetVertexShader(m_LVertexVS);
    m_pD3DDevice8->EndStateBlock(&m_StateBlock);
    m_SceneBegun = false;
    return I3D_OK;
}

// FUNCTION: LS3DF 0x1006e740
// FUNCTION: LS3DF11 0x1006b7d0
LS3D_RESULT IGraph::SetViewPort(LS3D_VIEWPORT *viewport)
{
    m_D3DViewPort8 = *(D3DVIEWPORT8 *)viewport;
    return m_pD3DDevice8->SetViewport(&m_D3DViewPort8) >= 0 ? I3D_OK : I3DERR_GENERIC;
}

// FUNCTION: LS3DF 0x1006e780
// FUNCTION: LS3DF11 0x1006b810
LS3D_VIEWPORT *IGraph::GetViewPort()
{
    return (LS3D_VIEWPORT *)&m_D3DViewPort8;
}

// The PCI vendor ids Init knows cards of
#define VENDOR_ATI 0x1002
#define VENDOR_MATROX 0x102b
#define VENDOR_3DFX 0x121a
#define VENDOR_S3 0x5333

// Creates the window and the device after Close, logs the system, and finds the formats to use
// FUNCTION: LS3DF 0x1006e790
// FUNCTION: LS3DF11 0x1006b820
LS3D_RESULT IGraph::Init(IGRAPH_INIT_DESC *desc)
{
    // DirectX 8.1 brought this DLL
    HMODULE dll = LoadLibraryA("dpnhpast.dll");
    if (!dll) {
        dbgPrintf("ERROR! DirectX version is lower 8.1 !");
        return I3DERR_UNSUPPORTED;
    }
    FreeLibrary(dll);
    if (!desc)
        return I3DERR_INVALIDPARAMS;
    m_InitDesc = *desc;
    Close();
    memset(&volumeStats, 0, sizeof(volumeStats));
    WNDCLASSEXA wc;
    wc.cbSize = sizeof(wc);
    wc.style = CS_CLASSDC;
    wc.lpfnWndProc = WindowProc;
    wc.cbClsExtra = 0;
    wc.cbWndExtra = 0;
    wc.hInstance = m_InitDesc.hinstance;
    wc.hIcon = NULL;
    wc.hCursor = LoadCursorA(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH);
    wc.lpszMenuName = NULL;
    wc.lpszClassName = "LS3D";
    wc.hIconSm = NULL;
    if (!RegisterClassExA(&wc)) {
        dbgPrintf("IGraph::Init() - Error register window class !!");
        return I3DERR_GENERIC;
    }
    if (m_InitDesc.flags & IGRAPH_FULLSCREEN) {
        m_InitDesc.flags &= ~IGRAPH_CHILD_WINDOW;
        SetRect(&m_InitDesc.child_rect, 0, 0, 0, 0);
        m_InitDesc.x = 0;
        m_InitDesc.y = 0;
        m_InitDesc.flags &= ~IGRAPH_MENU;
        m_InitDesc.menu = NULL;
        m_MainHWnd = CreateWindowExA(WS_EX_TOPMOST, "LS3D", "LS3D engine", WS_VISIBLE, m_InitDesc.x, m_InitDesc.y,
            m_InitDesc.width, m_InitDesc.height, GetDesktopWindow(), NULL, wc.hInstance, NULL);
        if (!m_MainHWnd)
            return I3DERR_GENERIC;
        UpdateWindow(m_MainHWnd);
    } else {
        int frame_x = GetSystemMetrics(SM_CXFIXEDFRAME);
        int frame_y = GetSystemMetrics(SM_CYFIXEDFRAME);
        int caption = GetSystemMetrics(SM_CYCAPTION);
        int menu = 0;
        if (m_InitDesc.flags & IGRAPH_MENU) {
            if (!m_InitDesc.menu) {
                // The menu is LS3DF's own, but this DLL isn't "LS3D.DLL": the module handle is NULL
                HMODULE module = GetModuleHandleA("LS3D.DLL");
                m_InitDesc.menu = LoadMenuA(module, MAKEINTRESOURCE(IDR_MENU));
            }
            menu = GetSystemMetrics(SM_CYMENU);
        }
        // The window around the client area, its size in right and bottom. A RECT, as in Insanity3D: its fields that
        // don't get a register live in the struct, which the frame overlaps with later aggregates (right at depth32[2])
        RECT rc;
        rc.left = m_InitDesc.x - frame_x;
        rc.top = m_InitDesc.y - menu - caption - frame_y;
        rc.right = m_InitDesc.width + frame_x * 2;
        rc.bottom = m_InitDesc.height + frame_y * 2 + menu + caption;
        m_MainHWnd = CreateWindowExA(0, "LS3D", "LS3D engine", WS_POPUP | WS_VISIBLE | WS_CAPTION | WS_SYSMENU |
            WS_MINIMIZEBOX, rc.left, rc.top, rc.right, rc.bottom, GetDesktopWindow(), m_InitDesc.menu, wc.hInstance,
            NULL);
        if (!m_MainHWnd) {
            dbgPrintf("IGraph::Init() - Error create m_MainHWnd !!");
            return I3DERR_GENERIC;
        }
        UpdateWindow(m_MainHWnd);
        if (m_InitDesc.flags & IGRAPH_CHILD_WINDOW) {
            m_ChildHWnd = CreateWindowExA(0, "LS3D", "LS3D engine", WS_CHILD | WS_VISIBLE, m_InitDesc.child_rect.left,
                m_InitDesc.child_rect.top, m_InitDesc.child_rect.right, m_InitDesc.child_rect.bottom, m_MainHWnd,
                NULL, wc.hInstance, NULL);
            if (!m_ChildHWnd) {
                dbgPrintf("IGraph::Init() - Error create m_ChildHWnd !!");
                return I3DERR_GENERIC;
            }
            UpdateWindow(m_ChildHWnd);
        }
    }
    SetFocus(m_MainHWnd);
    m_pD3D8 = Direct3DCreate8(D3D_SDK_VERSION);
    if (!m_pD3D8) {
        dbgPrintf("IGraph::Init() - Error create D3D8 object !!");
        return I3DERR_GENERIC;
    }

    // The modes, once for each size and format, and the formats (the variable takes the current mode later)
    D3DDISPLAYMODE mode;
    int i;
    int num_modes = m_pD3D8->GetAdapterModeCount(m_InitDesc.adapter);
    while (num_modes) {
        m_pD3D8->EnumAdapterModes(m_InitDesc.adapter, --num_modes, &mode);
        bool found = false;
        for (i = m_AdapterModeList.size(); i--; ) {
            if (mode.Width == m_AdapterModeList[i].Width && mode.Height == m_AdapterModeList[i].Height &&
                    mode.Format == m_AdapterModeList[i].Format) {
                found = true;
                break;
            }
        }
        if (!found) {
            mode.RefreshRate = 0;
            m_AdapterModeList.push_back(mode);
        }
        found = false;
        for (i = m_AdapterFormatList.size(); i--; ) {
            if (mode.Format == m_AdapterFormatList[i]) {
                found = true;
                break;
            }
        }
        if (!found)
            m_AdapterFormatList.push_back(mode.Format);
    }
    qsort(&m_AdapterModeList[0], m_AdapterModeList.size(), sizeof(D3DDISPLAYMODE), SortModesCallback);

    _p_info cpu;
    memset(&cpu, 0, sizeof(cpu));
    _cpuid(&cpu);
    OSVERSIONINFOEXA os;
    memset(&os, 0, sizeof(os));
    os.dwOSVersionInfoSize = sizeof(os);
    GetVersionExA((OSVERSIONINFOA *)&os);
    char os_name[50];
    strcpy(os_name, "Windows ??");
    switch (os.dwMajorVersion) {
    case 5:
        switch (os.dwMinorVersion) {
        case 0:
            strcpy(os_name, "Windows 2000");
            break;
        case 1:
            strcpy(os_name, "Windows XP");
            break;
        }
        break;
    case 4:
        if (os.dwMinorVersion)
            strcpy(os_name, "Windows 9x/ME");
        else
            strcpy(os_name, "Windows NT 4.0");
        break;
    case 3:
        switch (os.dwMinorVersion) {
        case 0:
            strcpy(os_name, "Windows NT 3.0");
            break;
        case 1:
            strcpy(os_name, "Windows 3.1");
            break;
        }
        break;
    }
    dbgPrintf("\nDetected OS: %s ver. %i.%i.%i %s", os_name, os.dwMajorVersion, os.dwMinorVersion,
        LOWORD(os.dwBuildNumber), os.szCSDVersion);
    dbgPrintf("Detected CPU: %s, %s %iMHz, family:%i, model:%i, stepping:%i", cpu.v_name, cpu.model_name, GetCPUSpeed(),
        cpu.family, cpu.model, cpu.stepping);
    dbgPrintf("This DLL uses standard x87 math");
    if (m_InitDesc.flags & IGRAPH_LOG) {
        dbgPrintf("All usable display modes:");
        for (i = m_AdapterModeList.size(); i--; ) {
            D3DDISPLAYMODE m = m_AdapterModeList[i];
            dbgPrintf("   Width: %4i, Height: %4i, Format: %s", m.Width, m.Height, GetFormatName(m.Format));
        }
        dbgPrintf("");
    }

    HRESULT hr = m_pD3D8->GetAdapterDisplayMode(m_InitDesc.adapter, &mode);
    if (FAILED(hr)) {
        DX_ERROR(hr, 2137);
        return I3DERR_GENERIC;
    }
    D3DADAPTER_IDENTIFIER8 id;
    hr = m_pD3D8->GetAdapterIdentifier(m_InitDesc.adapter, D3DENUM_NO_WHQL_LEVEL, &id);
    if (FAILED(hr)) {
        DX_ERROR(hr, 2141);
        return I3DERR_GENERIC;
    }
    dbgPrintf("Current display mode: %ix%i, %iHz, format: %s \n", mode.Width, mode.Height,
        mode.RefreshRate, GetFormatName(mode.Format));
    dbgPrintf("Using adapter number: %i", m_InitDesc.adapter);
    dbgPrintf("              Driver: %s", id.Driver);
    dbgPrintf("         Description: %s", id.Description);
    dbgPrintf("      Driver version: %d.%02d.%02d.%04d", HIWORD(id.DriverVersion.HighPart),
        LOWORD(id.DriverVersion.HighPart), HIWORD(id.DriverVersion.LowPart), LOWORD(id.DriverVersion.LowPart));
    dbgPrintf("           Vendor ID: %lX", id.VendorId);
    dbgPrintf("           Device ID: %lX", id.DeviceId);
    dbgPrintf("           SubSys ID: %lX", id.SubSysId);
    dbgPrintf("            Revision: %lX", id.Revision);
    dbgPrintGuid(&id.DeviceIdentifier);
    dbgPrintf("");
    D3DCAPS8 caps;
    hr = m_pD3D8->GetDeviceCaps(m_InitDesc.adapter, m_D3DDevType, &caps);
    if (FAILED(hr)) {
        DX_ERROR(hr, 2167);
        return I3DERR_GENERIC;
    }

    // What the card can't do, by its caps and by its make
    if (m_InitDesc.flags & IGRAPH_CLIP_ALWAYS)
        m_ProblemFlags |= PROBLEM_CLIP_ALWAYS;
    if (caps.MaxSimultaneousTextures < 2) {
        m_ProblemFlags |= PROBLEM_CLIP_ALWAYS | PROBLEM_NO_MODULATE2X | PROBLEM_NO_DXT;
        m_InitDesc.flags |= IGRAPH_MULTIPASS;
    }
    // Textures up to 256 wide: 3dfx's cards up to the Voodoo3
    if (caps.MaxTextureWidth == 256) {
        m_ProblemFlags |= PROBLEM_NO_MODULATE2X | PROBLEM_NO_DXT;
        m_InitDesc.flags |= IGRAPH_MULTIPASS;
    }
    if (id.VendorId == VENDOR_3DFX) {
        // The VSA-100: Voodoo4 and Voodoo5
        if (id.DeviceId == 9)
            m_ProblemFlags |= PROBLEM_NO_DXT;
    } else if (id.VendorId == VENDOR_S3) {
        // Savage4, Savage/MX
        if (id.DeviceId == 0x8a22 || id.DeviceId == 0x8c10) {
            m_ProblemFlags |= PROBLEM_NO_MODULATE2X | PROBLEM_NO_DXT | PROBLEM_NO_BLENDFACTORALPHA |
                PROBLEM_NO_BLENDCURRENTALPHA;
            m_InitDesc.flags |= IGRAPH_MULTIPASS;
        }
    } else if (id.VendorId == VENDOR_MATROX) {
        // G200 AGP and PCI, G100 PCI and AGP, Millennium II AGP and PCI, Mystique, Millennium
        if (id.DeviceId == 0x521 || id.DeviceId == 0x520 || id.DeviceId == 0x1000 || id.DeviceId == 0x1001 ||
                id.DeviceId == 0x51f || id.DeviceId == 0x51b || id.DeviceId == 0x51a || id.DeviceId == 0x519) {
            m_ProblemFlags |= PROBLEM_CLIP_ALWAYS | PROBLEM_NO_MODULATE2X | PROBLEM_NO_DXT | PROBLEM_NO_FOG;
            m_InitDesc.flags |= IGRAPH_MULTIPASS;
        }
        // G550
        if (id.DeviceId == 0x2527)
            m_ProblemFlags |= PROBLEM_CLIP_ALWAYS;
    } else if (id.VendorId == VENDOR_ATI) {
        // Every card
        m_ProblemFlags |= PROBLEM_CLIP_ALWAYS | PROBLEM_ZBIAS_SCALE;
    }
    if ((m_InitDesc.flags & IGRAPH_HWTL) && (caps.DevCaps & D3DDEVCAPS_HWTRANSFORMANDLIGHT)) {
        m_HardwareCaps |= HWCAPS_HWTL;
        dbgPrintf("Using HARDWARE T&L.");
    }
    if (m_InitDesc.flags & IGRAPH_MULTIPASS)
        dbgPrintf("Using MULTIPASS rendering.");
    else {
        m_HardwareCaps |= HWCAPS_SINGLEPASS;
        dbgPrintf("Using SINGLEPASS rendering.");
    }
    if (!(m_HardwareCaps & HWCAPS_SINGLEPASS) && (m_HardwareCaps & HWCAPS_HWTL)) {
        dbgPrintf("\nWARNING ! HARDWARE TRANSFORMATIONS and MULTIPASS cannot be set simultaneously !!! "
            "Forcing software transformations !\n");
        m_HardwareCaps &= ~HWCAPS_HWTL;
    }
    if ((caps.TextureOpCaps & D3DTEXOPCAPS_MODULATE2X) && !(m_ProblemFlags & PROBLEM_NO_MODULATE2X))
        m_Modulate2X = D3DTOP_MODULATE2X;
    else {
        m_Modulate2X = D3DTOP_MODULATE;
        Float128 = 255.0f;
    }
    if (!(caps.TextureOpCaps & D3DTEXOPCAPS_BLENDCURRENTALPHA))
        m_ProblemFlags |= PROBLEM_NO_BLENDCURRENTALPHA;
    if (!(caps.TextureOpCaps & D3DTEXOPCAPS_BLENDFACTORALPHA))
        m_ProblemFlags |= PROBLEM_NO_BLENDFACTORALPHA;
    if (!(caps.TextureOpCaps & D3DTEXOPCAPS_ADD))
        m_ProblemFlags |= PROBLEM_NO_ADD;
    m_MaxTextureWidth = caps.MaxTextureWidth;
    m_MaxTextureHeight = caps.MaxTextureHeight;

    // The back buffer: the desktop's format in a window, a mode of the wanted depth on the full screen
    memset(&m_D3DPresentParams, 0, sizeof(m_D3DPresentParams));
    if (!(m_InitDesc.flags & IGRAPH_FULLSCREEN)) {
        m_D3DPresentParams.Windowed = TRUE;
        m_D3DPresentParams.BackBufferFormat = mode.Format;
        if (mode.Format == D3DFMT_R5G6B5 || mode.Format == D3DFMT_X1R5G5B5 ||
                mode.Format == D3DFMT_A1R5G5B5)
            m_InitDesc.bpp = 16;
        if (mode.Format == D3DFMT_R8G8B8 || mode.Format == D3DFMT_X8R8G8B8 ||
                mode.Format == D3DFMT_A8R8G8B8)
            m_InitDesc.bpp = 32;
        m_D3DPresentParams.hDeviceWindow = m_InitDesc.flags & IGRAPH_CHILD_WINDOW ? m_ChildHWnd : m_MainHWnd;
    } else {
        m_D3DPresentParams.FullScreen_RefreshRateInHz = m_InitDesc.refresh_rate;
        m_D3DPresentParams.FullScreen_PresentationInterval = m_InitDesc.flags & IGRAPH_VSYNC ?
            D3DPRESENT_INTERVAL_ONE : D3DPRESENT_INTERVAL_IMMEDIATE;
        m_D3DPresentParams.BackBufferWidth = m_InitDesc.width;
        m_D3DPresentParams.BackBufferHeight = m_InitDesc.height;
        m_D3DPresentParams.BackBufferCount = m_InitDesc.flags & IGRAPH_TRIPLE_BUFFER ? 2 : 1;
        bool found = false;
        for (i = m_AdapterModeList.size(); i--; ) {
            if (m_AdapterModeList[i].Width == m_InitDesc.width &&
                    m_AdapterModeList[i].Height == m_InitDesc.height) {
                if (m_InitDesc.bpp == 16) {
                    if (m_AdapterModeList[i].Format == D3DFMT_R5G6B5 ||
                            m_AdapterModeList[i].Format == D3DFMT_X1R5G5B5 ||
                            m_AdapterModeList[i].Format == D3DFMT_A1R5G5B5) {
                        found = true;
                        break;
                    }
                } else if (m_InitDesc.bpp == 32) {
                    if (m_AdapterModeList[i].Format == D3DFMT_R8G8B8 ||
                            m_AdapterModeList[i].Format == D3DFMT_X8R8G8B8 ||
                            m_AdapterModeList[i].Format == D3DFMT_A8R8G8B8) {
                        found = true;
                        break;
                    }
                }
            }
        }
        if (found)
            m_D3DPresentParams.BackBufferFormat = m_AdapterModeList[i].Format;
        if (!m_D3DPresentParams.BackBufferFormat) {
            dbgPrintf("IGraph::Init() - Error. Useful BackBuffer format not found !!");
            return I3DERR_GENERIC;
        }
    }

    // The depth buffer: the formats with stencil first, from the end
    m_D3DPresentParams.EnableAutoDepthStencil = TRUE;
    D3DFORMAT depth16[] = {D3DFMT_D15S1, D3DFMT_D16, D3DFMT_D24X8, D3DFMT_D32};
    D3DFORMAT depth32[] = {D3DFMT_D24X4S4, D3DFMT_D24S8, D3DFMT_D24X8, D3DFMT_D32};
    D3DFORMAT *depth;
    if (m_InitDesc.bpp == 16)
        depth = depth16;
    else
        depth = depth32;
    for (int num_depth = sizeof(depth16) / sizeof(*depth16); num_depth--; ) {
        if (IsDepthFormatOk(depth[num_depth], m_D3DPresentParams.BackBufferFormat,
                m_D3DPresentParams.BackBufferFormat)) {
            m_D3DPresentParams.AutoDepthStencilFormat = depth[num_depth];
            break;
        }
    }
    if (m_InitDesc.flags & IGRAPH_LOCKABLE_ZBUFFER)
        m_D3DPresentParams.AutoDepthStencilFormat = D3DFMT_D16_LOCKABLE;
    else {
        if (!m_D3DPresentParams.AutoDepthStencilFormat) {
            dbgPrintf("IGraph::Init() - Error. Useful Z-Buffer format not found !!");
            return I3DERR_GENERIC;
        }
        if (m_D3DPresentParams.AutoDepthStencilFormat == D3DFMT_D15S1 ||
                m_D3DPresentParams.AutoDepthStencilFormat == D3DFMT_D24X4S4 ||
                m_D3DPresentParams.AutoDepthStencilFormat == D3DFMT_D24S8)
            m_HardwareCaps |= HWCAPS_STENCIL;
    }

    // Full scene antialiasing
    D3DMULTISAMPLE_TYPE multi_sample = D3DMULTISAMPLE_NONE;
    D3DSWAPEFFECT swap_effect = D3DSWAPEFFECT_FLIP;
    if (m_InitDesc.flags & (IGRAPH_FSAA2 | IGRAPH_FSAA4)) {
        if (m_InitDesc.flags & IGRAPH_FSAA2) {
            if (m_InitDesc.flags & IGRAPH_LOG)
                dbgPrintf("Trying to use 2 samples Full Scene AntiAliasing ...");
            multi_sample = D3DMULTISAMPLE_2_SAMPLES;
        } else {
            if (m_InitDesc.flags & IGRAPH_LOG)
                dbgPrintf("Trying to use 4 samples Full Scene AntiAliasing ...");
            multi_sample = D3DMULTISAMPLE_4_SAMPLES;
        }
        if (SUCCEEDED(m_pD3D8->CheckDeviceMultiSampleType(m_InitDesc.adapter, D3DDEVTYPE_HAL,
                m_D3DPresentParams.BackBufferFormat, m_D3DPresentParams.Windowed, multi_sample))) {
            if (m_InitDesc.flags & IGRAPH_LOG)
                dbgPrintf("OK... FSAA enabled.\n");
            swap_effect = D3DSWAPEFFECT_DISCARD;
        } else {
            if (m_InitDesc.flags & IGRAPH_LOG)
                dbgPrintf("ERROR... cannot use FSAA with current backbuffer format !\n");
            m_InitDesc.flags &= ~(IGRAPH_FSAA2 | IGRAPH_FSAA4);
            multi_sample = D3DMULTISAMPLE_NONE;
        }
    }
    m_D3DPresentParams.SwapEffect = swap_effect;
    m_D3DPresentParams.MultiSampleType = multi_sample;
    if (m_D3DPresentParams.Windowed) {
        int sy = m_InitDesc.flags & IGRAPH_CHILD_WINDOW ? m_InitDesc.child_rect.bottom : m_InitDesc.height;
        int sx = m_InitDesc.flags & IGRAPH_CHILD_WINDOW ? m_InitDesc.child_rect.right : m_InitDesc.width;
        dbgPrintf("Trying to create device with WINDOWED mode: %ix%i, %iHz, BackFormat: %s, DepthFormat: %s", sx, sy,
            mode.RefreshRate, GetFormatName(m_D3DPresentParams.BackBufferFormat),
            GetFormatName(m_D3DPresentParams.AutoDepthStencilFormat));
    } else {
        dbgPrintf("Trying to create device with FULLSCREEN mode: %ix%i, %iHz, BackFormat: %s, DepthFormat: %s",
            m_D3DPresentParams.BackBufferWidth, m_D3DPresentParams.BackBufferHeight,
            m_D3DPresentParams.FullScreen_RefreshRateInHz, GetFormatName(m_D3DPresentParams.BackBufferFormat),
            GetFormatName(m_D3DPresentParams.AutoDepthStencilFormat));
    }
    if (m_InitDesc.flags & IGRAPH_REFERENCE) {
        dbgPrintf("\nIGraph::Init() - Warning. SLOW REFERENCE RASTERIZER used !!\n");
        m_D3DDevType = D3DDEVTYPE_REF;
    }
    hr = m_pD3D8->CreateDevice(m_InitDesc.adapter, m_D3DDevType, m_MainHWnd, (m_HardwareCaps & HWCAPS_HWTL ?
        D3DCREATE_MIXED_VERTEXPROCESSING : D3DCREATE_SOFTWARE_VERTEXPROCESSING) | D3DCREATE_MULTITHREADED,
        &m_D3DPresentParams, &m_pD3DDevice8);
    if (FAILED(hr)) {
        DX_ERROR(hr, 2547);
        return I3DERR_GENERIC;
    }
    m_pD3DDevice8->SetTextureStageState(0, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
    m_pD3DDevice8->SetTextureStageState(0, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
    m_pD3DDevice8->SetTextureStageState(0, D3DTSS_MIPFILTER, D3DTEXF_POINT);
    m_pD3DDevice8->SetTextureStageState(1, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
    m_pD3DDevice8->SetTextureStageState(1, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
    m_pD3DDevice8->SetTextureStageState(1, D3DTSS_MIPFILTER, D3DTEXF_POINT);
    m_pD3DDevice8->SetRenderState(D3DRS_DITHERENABLE, TRUE);
    m_pD3DDevice8->SetRenderState(D3DRS_ZENABLE, D3DZB_TRUE);
    if (m_InitDesc.flags & (IGRAPH_FSAA2 | IGRAPH_FSAA4))
        m_pD3DDevice8->SetRenderState(D3DRS_MULTISAMPLEANTIALIAS, TRUE);
    if (!(m_HardwareCaps & HWCAPS_HWTL))
        m_pD3DDevice8->SetRenderState(D3DRS_SOFTWAREVERTEXPROCESSING, TRUE);
    m_pD3DDevice8->SetTextureStageState(0, D3DTSS_MIPMAPLODBIAS, F2DW(0.0f));
    m_pD3DDevice8->SetRenderState(D3DRS_ALPHAREF, m_AlphaRefValue);
    ResetDevice(false);
    hr = m_pD3D8->GetAdapterDisplayMode(m_InitDesc.adapter, &mode);
    if (FAILED(hr)) {
        DX_ERROR(hr, 2583);
        return I3DERR_GENERIC;
    }
    m_D3DViewPort8.X = 0;
    m_D3DViewPort8.Y = 0;
    m_D3DViewPort8.Width = Scrn_sx();
    m_D3DViewPort8.Height = Scrn_sy();
    m_D3DViewPort8.MinZ = 0.0f;
    m_D3DViewPort8.MaxZ = 1.0f;

    // The texture formats
    if (IsTextureFormatOk(D3DFMT_R5G6B5, mode.Format))
        m_TexturePixelFormat = D3DFMT_R5G6B5;
    else if (IsTextureFormatOk(D3DFMT_X1R5G5B5, mode.Format))
        m_TexturePixelFormat = D3DFMT_X1R5G5B5;
    else if (IsTextureFormatOk(D3DFMT_A1R5G5B5, mode.Format))
        m_TexturePixelFormat = D3DFMT_A1R5G5B5;
    else
        dbgPrintf("IGraph::Init() - Error. Useful 16bit texture format not found !!");
    if (IsTextureFormatOk(D3DFMT_R5G6B5, mode.Format))
        m_TexturePixelFormat = D3DFMT_R5G6B5;
    else if (IsTextureFormatOk(D3DFMT_X1R5G5B5, mode.Format))
        m_TexturePixelFormat = D3DFMT_X1R5G5B5;
    else if (IsTextureFormatOk(D3DFMT_A1R5G5B5, mode.Format))
        m_TexturePixelFormat = D3DFMT_A1R5G5B5;
    else {
        dbgPrintf("IGraph::Init() - Error. Useful 16bit texture format not found !!");
        return I3DERR_BADTEXTUREFORMAT;
    }
    if (IsTextureFormatOk(D3DFMT_A1R5G5B5, mode.Format))
        m_Alpha1TexturePixelFormat = D3DFMT_A1R5G5B5;
    else {
        dbgPrintf("IGraph::Init() - Error. Useful 1bit Alpha texture format not found !!");
        return I3DERR_BADTEXTUREFORMAT;
    }
    if (IsTextureFormatOk(D3DFMT_A4R4G4B4, mode.Format))
        m_AlphaTexturePixelFormat = D3DFMT_A4R4G4B4;
    else if (IsTextureFormatOk(D3DFMT_A8R8G8B8, mode.Format))
        m_AlphaTexturePixelFormat = D3DFMT_A8R8G8B8;
    else {
        dbgPrintf("IGraph::Init() - Error. Useful Alpha texture format not found !!");
        return I3DERR_BADTEXTUREFORMAT;
    }
    if (IsTextureFormatOk(D3DFMT_A8R8G8B8, mode.Format))
        m_TrueColorTexturePixelFormat = D3DFMT_A8R8G8B8;
    if (!(m_ProblemFlags & PROBLEM_NO_DXT)) {
        if (IsTextureFormatOk(D3DFMT_DXT1, mode.Format)) {
            m_HardwareCaps |= HWCAPS_DXT;
            m_DXTTexturePixelFormat = D3DFMT_DXT1;
        }
        if (IsTextureFormatOk(D3DFMT_DXT3, mode.Format)) {
            m_HardwareCaps |= HWCAPS_DXT;
            m_DXTAlphaTexturePixelFormat = D3DFMT_DXT3;
        }
    }
    dbgPrintf("\nMaximum available texture memory ( AGP + VRAM ): %i MB",
        m_pD3DDevice8->GetAvailableTextureMem() >> 20);
    dbgPrintf("\nUsing texture formats:");
    dbgPrintf("   16bit textures: %s", GetFormatName(m_TexturePixelFormat));
    dbgPrintf("   1bit Alpha textures: %s", GetFormatName(m_Alpha1TexturePixelFormat));
    dbgPrintf("   Alpha textures: %s", GetFormatName(m_AlphaTexturePixelFormat));
    dbgPrintf("   TrueColor textures: %s", GetFormatName(m_TrueColorTexturePixelFormat > 0 ?
        m_TrueColorTexturePixelFormat : (D3DFORMAT)-1));
    dbgPrintf("   DXT1 textures: %s", GetFormatName(m_DXTTexturePixelFormat > 0 ? m_DXTTexturePixelFormat :
        (D3DFORMAT)-1));
    dbgPrintf("   DXT3 textures: %s", GetFormatName(m_DXTAlphaTexturePixelFormat > 0 ? m_DXTAlphaTexturePixelFormat :
        (D3DFORMAT)-1));
    dbgPrintf("\n");

    hr = DirectInput8Create(m_InitDesc.hinstance, DIRECTINPUT_VERSION, IID_IDirectInput8A, (void **)&m_pDI8, NULL);
    if (FAILED(hr)) {
        DX_ERROR(hr, 2708);
        return I3DERR_GENERIC;
    }
    m_LeftHandedMouse = GetSystemMetrics(SM_SWAPBUTTON) != 0;
    ResetRenderProps();
    if (m_HardwareCaps & HWCAPS_HWTL) {
        if (!cVBMan.m_Alloc(D3DFVF_XYZ | D3DFVF_DIFFUSE | D3DFVF_TEX1, D3DUSAGE_DYNAMIC | D3DUSAGE_WRITEONLY,
                sizeof(LVERTEX), IGRAPH_VB_SIZE, m_GlobalComplVBStr, VF_LVERTEX, false))
            dbgPrintf("Error creating Global Vertex Buffer !");
        if (!cIBMan.m_Alloc(D3DUSAGE_DYNAMIC | D3DUSAGE_WRITEONLY, IGRAPH_IB_SIZE, m_GlobalComplIBStr))
            dbgPrintf("Error creating Global Index Buffer !");
    }
    if (caps.Caps2 & D3DCAPS2_FULLSCREENGAMMA) {
        m_HardwareCaps |= HWCAPS_GAMMA;
        LS3DGAMMARAMP ramp;
        GetGammaRamp(&ramp);
        // Whether the card's ramp has 8 bits only (GetGammaRamp then widens it)
        m_HardwareCaps |= HWCAPS_GAMMA8;
        for (i = sizeof(ramp.red) / sizeof(*ramp.red); i--; ) {
            if (ramp.red[i] > 0xff || ramp.green[i] > 0xff || ramp.blue[i] > 0xff)
                m_HardwareCaps &= ~HWCAPS_GAMMA8;
        }
    }
    if (m_InitDesc.flags & IGRAPH_RENDER_THREAD) {
        RestoreManagedTextures(m_InitDesc.flags);
        m_TextureManagerThreadCanRun = true;
        m_hTextureManager = CreateThread(NULL, 0, RenderThreadProc, NULL, 0, &m_TextureManagerThreadID);
        SetThreadPriority(m_hTextureManager, THREAD_PRIORITY_NORMAL);
    }
    Clear(0, 1.0f, D3DCLEAR_TARGET | D3DCLEAR_ZBUFFER);
    Present();
    Clear(0, 1.0f, D3DCLEAR_TARGET | D3DCLEAR_ZBUFFER);
    Present();
    m_InitIsOK = true;
    return I3D_OK;
}

// FUNCTION: LS3DF 0x10070180
// FUNCTION: LS3DF11 0x1006d210
bool IGraph::IsInit()
{
    return m_InitIsOK;
}

// FUNCTION: LS3DF 0x10070190
// FUNCTION: LS3DF11 0x1006d220
IGRAPH_INIT_DESC *IGraph::GetResInitDesc()
{
    return &m_InitDesc;
}

// Releases everything Init made, and the textures still alive (which it lists in the log)
// FUNCTION: LS3DF 0x100701a0
// FUNCTION: LS3DF11 0x1006d230
void IGraph::Close()
{
    ClipCursor(NULL);
    if ((m_InitDesc.flags & IGRAPH_RENDER_THREAD) && m_TextureManagerThreadCanRun) {
        m_TextureManagerThreadCanRun = false;
        WaitForSingleObject(m_hTextureManager, INFINITE);
        CloseHandle(m_hTextureManager);
    }
    m_LeftHandedMouse = false;
    if (m_GlobalComplVBStr.vb) {
        cVBMan.m_Free(m_GlobalComplVBStr);
        memset(&m_GlobalComplVBStr, 0, sizeof(m_GlobalComplVBStr));
    }
    if (m_GlobalComplIBStr.ib) {
        cIBMan.m_Free(m_GlobalComplIBStr);
        memset(&m_GlobalComplIBStr, 0, sizeof(m_GlobalComplIBStr));
    }
    cVBMan.m_FreeAllUnusedVBuffers(NULL);
    cIBMan.m_FreeAllUnusedIBuffers();
    cVBMan.m_FreeAllVBuffers();
    cIBMan.m_FreeAllIBuffers();
    ClearMapDirs();
    int i;
    if (m_CachedTextureList.size() > 0) {
        dbgPrintf("\nWARNING! Releasing unreleased CACHED textures:");
        for (i = m_CachedTextureList.size(); i--; ) {
            dbgPrintf("   %s, %s, Refs:%i", &m_CachedTextureList[i]->m_FileName[0],
                &m_CachedTextureList[i]->m_AlphaFileName[0], m_CachedTextureList[i]->m_RefCount);
            while (m_CachedTextureList[i]->Release());
        }
        m_CachedTextureList.clear();
    }
    if (m_UncachedTextureList.size() > 0) {
        dbgPrintf("\nWARNING! Releasing unreleased UNCACHED textures:");
        for (i = m_UncachedTextureList.size(); i--; ) {
            dbgPrintf("   %s, %s, Refs:%i", &m_UncachedTextureList[i]->m_FileName[0],
                &m_UncachedTextureList[i]->m_AlphaFileName[0], m_UncachedTextureList[i]->m_RefCount);
            while (m_UncachedTextureList[i]->Release());
        }
        m_UncachedTextureList.clear();
    }
    m_DXTTexturePixelFormat = D3DFMT_UNKNOWN;
    m_DXTAlphaTexturePixelFormat = D3DFMT_UNKNOWN;
    m_TexturePixelFormat = D3DFMT_UNKNOWN;
    m_AlphaTexturePixelFormat = D3DFMT_UNKNOWN;
    m_Alpha1TexturePixelFormat = D3DFMT_UNKNOWN;
    m_TrueColorTexturePixelFormat = D3DFMT_UNKNOWN;
    m_AdapterModeList.clear();
    m_AdapterFormatList.clear();
    KeyboardClose();
    MouseClose();
    memset(&m_D3DPresentParams, 0, sizeof(m_D3DPresentParams));
    memset(&m_D3DViewPort8, 0, sizeof(m_D3DViewPort8));
    m_HardwareCaps = 0;
    m_ProblemFlags = 0;
    m_Modulate2X = D3DTOP_MODULATE;
    m_MaxTextureWidth = 0;
    m_MaxTextureHeight = 0;
    if (m_pDI8) {
        m_pDI8->Release();
        m_pDI8 = NULL;
    }
    if (m_pD3DDevice8) {
        m_pD3DDevice8->DeleteStateBlock(m_StateBlock);
        m_StateBlock = 0;
        if (m_InitDesc.flags & IGRAPH_RENDER_THREAD) {
            TerminateThread(m_hTextureManager, 0);
            ReleaseAllManagedTextures();
        }
        m_hTextureManager = NULL;
        m_pD3DDevice8->Release();
        m_pD3DDevice8 = NULL;
    }
    if (m_pD3D8) {
        m_pD3D8->Release();
        m_pD3D8 = NULL;
        CoUninitialize();
    }
    m_InitIsOK = false;
}

// FUNCTION: LS3DF 0x100704e0
// FUNCTION: LS3DF11 0x1006d570
int IGraph::Scrn_sx()
{
    return m_InitDesc.flags & IGRAPH_CHILD_WINDOW ? m_InitDesc.child_rect.right : m_InitDesc.width;
}

// FUNCTION: LS3DF 0x10070500
// FUNCTION: LS3DF11 0x1006d590
int IGraph::Scrn_sy()
{
    return m_InitDesc.flags & IGRAPH_CHILD_WINDOW ? m_InitDesc.child_rect.bottom : m_InitDesc.height;
}

// FUNCTION: LS3DF 0x10070520
// FUNCTION: LS3DF11 0x1006d5b0
int IGraph::BPP()
{
    return m_InitDesc.bpp;
}

// FUNCTION: LS3DF 0x10070530
// FUNCTION: LS3DF11 0x1006d5c0
D3DFORMAT IGraph::GetD3DFormat()
{
    return m_D3DPresentParams.BackBufferFormat;
}

// Reads an image's size and depth from its header. With a handle the file stays open, at its start, for the caller to
// read. With flags & 1 nothing is read.
// FUNCTION: LS3DF 0x10070540
// FUNCTION: LS3DF11 0x1006d5d0
LS3D_RESULT IGraph::GetImageInfo(const char *name, ushort &sx, ushort &sy, uchar &bpp, uint flags, int *handle)
{
    if (flags & 1)
        return I3D_OK;
    const char *ext = strrchr(name, '.');
    if (!ext)
        return I3DERR_BADTEXTURE;
    int type;
    if (ext[1] == 'b' || ext[1] == 'B')
        type = IMAGE_BMP;
    else if (ext[1] == 't' || ext[1] == 'T')
        type = IMAGE_TGA;
    else
        return I3DERR_BADTEXTUREFORMAT;
    int h = dtaOpen(name, false);
    if (h == DTA_INVALID_HANDLE)
        return I3DERR_NOFILE;
    switch (type) {
    case IMAGE_BMP: {
        BITMAPFILEHEADER file_header;
        if ((int)dtaRead(h, &file_header, sizeof(file_header)) <= 0) {
            dtaClose(h);
            return I3DERR_FILESYSTEM;
        }
        BITMAPINFOHEADER info_header;
        if ((int)dtaRead(h, &info_header, sizeof(info_header)) <= 0) {
            dtaClose(h);
            return I3DERR_FILESYSTEM;
        }
        sx = (ushort)info_header.biWidth;
        sy = (ushort)info_header.biHeight;
        bpp = (uchar)info_header.biBitCount;
        break;
    }
    case IMAGE_TGA: {
        S_tga_header header;
        if ((int)dtaRead(h, &header, sizeof(header)) <= 0) {
            dtaClose(h);
            return I3DERR_FILESYSTEM;
        }
        sx = header.width;
        sy = header.height;
        bpp = header.bits_per_pixel;
        break;
    }
    default:
        dbgPrintf("IGraph::GetImageInfo() - Unsupported file format %s !", name);
        dtaClose(h);
        return I3DERR_BADTEXTUREFORMAT;
    }
    if (handle) {
        *handle = h;
        dtaSeek(h, 0, FILE_BEGIN);
    } else
        dtaClose(h);
    return I3D_OK;
}

// The RLA file's numbers are big-endian (PC only, 3.76's names). External functions: SaveShot inlines them and the
// linker drops their copies.
short ShortL2BEndian(short x)
{
    return ((x & 0xff) << 8) | ((x >> 8) & 0xff);
}

int IntL2BEndian(int x)
{
    return ((uint)x >> 24) | ((x >> 8) & 0xff00) | ((x & 0xff00) << 8) | (x << 24);
}

// A Wavefront RLA file's header (the format's own field names)
struct S_rla_header {
    struct {
        short left, right, bottom, top;
    } window, active_window;
    short frame;
    short storage_type;
    short num_chan;
    short num_matte;
    short num_aux;
    short revision;
    char gamma[16];
    char red_pri[24];
    char green_pri[24];
    char blue_pri[24];
    char white_pt[24];
    int job_num;
    char name[128];
    char desc[128];
    char program[64];
    char machine[32];
    char user[32];
    char date[20];
    char aspect[24];
    char aspect_ratio[8];
    char chan[32];
    short field;
    char time[12];
    char filter[32];
    short chan_bits;
    short matte_type;
    short matte_bits;
    short aux_type;
    short aux_bits;
    char aux[32];
    char space[36];
    int next;
};

// Run-length encodes one byte of each pixel, (pixel & mask) >> shift, as an RLA channel: a run of n (2 to 128) equal
// bytes as n - 1 and the byte, n (up to 128) other bytes as -n and the bytes. Returns the encoded length.
// (PC only, name guessed)
// FUNCTION: LS3DF 0x100706d0
// FUNCTION: LS3DF11 0x1006d760
short RLE8Encode(uint *src, uchar *dst, int count, uint mask, uint shift)
{
    // The pointers are walked through copies, declared after len and left: with the parameters themselves, or in
    // another order, VC6 allocates other registers (walking src and dst themselves puts left and dst in memory and
    // mask in edx, where the original keeps those three in ebx, eax and ebp). About a thousand other spellings
    // (statement order, loop forms, helpers or macros, operand order, types) didn't change the allocation.
    int len = 0;
    int left = count;
    const uint *in = src;
    uchar *out = dst;
    while (left > 0) {
        int n;
        if (left > 2 && ((in[0] & mask) >> shift) == ((in[1] & mask) >> shift) &&
                ((in[1] & mask) >> shift) == ((in[2] & mask) >> shift)) {
            for (n = 2; n < left; n++) {
                if (((in[n] & mask) >> shift) != ((in[n - 1] & mask) >> shift))
                    break;
                if (n >= 127)
                    break;
            }
            *out++ = n - 1;
            *out++ = (uchar)((in[0] & mask) >> shift);
            in += n;
            len += 2;
            left -= n;
        } else {
            for (n = 1; n < left; n++) {
                if (left - n > 2 && ((in[n] & mask) >> shift) == ((in[n + 1] & mask) >> shift) &&
                        ((in[n + 1] & mask) >> shift) == ((in[n + 2] & mask) >> shift))
                    break;
                if (n >= 127)
                    break;
            }
            *out++ = -n;
            len++;
            for (int i = 0; i < n; i++) {
                *out++ = (uchar)((*in++ & mask) >> shift);
                len++;
                left--;
            }
        }
    }
    return len;
}

// Saves the frame (or the part rect's right and bottom give) as a TGA file, as deep as the back buffer is. With
// SAVESHOT_DEPTH it saves the depth instead, as an RLA file of the same name (.rla): the colors and the depth as floats.
// With SAVESHOT_MEMORY nothing is written to a file: the frame is copied bottom-up to the memory name points to (as 24
// bits with SAVESHOT_24BIT) and with SAVESHOT_DEPTH the depth to z_buffer.
// FUNCTION: LS3DF 0x10070890
// FUNCTION: LS3DF11 0x1006d920
bool IGraph::SaveShot(const char *name, RECT *rect, uint flags, void *z_buffer)
{
    if (!(flags & SAVESHOT_MEMORY) && !strstr(name, ".TGA") && !strstr(name, ".tga"))
        dbgPrintf("!!IGraph::SaveShot() - WARNING! File extension isn't .TGA !! %s", name);
    IDirect3DSurface8 *render_target = NULL;
    IDirect3DSurface8 *surface = NULL;
    IDirect3DSurface8 *depth = NULL;
    if (FAILED(m_pD3DDevice8->GetRenderTarget(&render_target)))
        return false;
    D3DSURFACE_DESC desc;
    if (FAILED(render_target->GetDesc(&desc))) {
        render_target->Release();
        return false;
    }
    if (!rect) {
        m_pD3DDevice8->CreateImageSurface(desc.Width, desc.Height, desc.Format, &surface);
        if (FAILED(m_pD3DDevice8->CopyRects(render_target, NULL, 0, surface, NULL))) {
            render_target->Release();
            return false;
        }
    } else {
        desc.Width = rect->right;
        desc.Height = rect->bottom;
        desc.Size = 0;
        m_pD3DDevice8->CreateImageSurface(desc.Width, desc.Height, desc.Format, &surface);
        POINT pt;
        pt.x = 0;
        pt.y = 0;
        if (FAILED(m_pD3DDevice8->CopyRects(render_target, rect, 1, surface, &pt))) {
            render_target->Release();
            return false;
        }
    }
    D3DLOCKED_RECT locked;
    if (FAILED(surface->LockRect(&locked, NULL, D3DLOCK_READONLY | D3DLOCK_NOSYSLOCK))) {
        render_target->Release();
        surface->Release();
        return false;
    }
    D3DLOCKED_RECT depth_locked;
    if ((flags & SAVESHOT_DEPTH) && !(flags & SAVESHOT_MEMORY)) {
        m_pD3DDevice8->GetDepthStencilSurface(&depth);
        if (FAILED(depth->LockRect(&depth_locked, rect, D3DLOCK_READONLY | D3DLOCK_NOSYSLOCK))) {
            dbgPrintf("!!IGraph::SaveShot() - ERROR! Z-buffer pixel format isn't LOCKABLE !!");
            return false;
        }
        char file_name[250];
        for (int i = strlen(name) - 1; i >= 0; i--) {
            if (name[i] == '.') {
                strncpy(file_name, name, i + 1);
                file_name[i + 1] = 'r';
                file_name[i + 2] = 'l';
                file_name[i + 3] = 'a';
                file_name[i + 4] = 0;
                break;
            }
        }
        int sx, sy;
        if (!rect) {
            sx = Scrn_sx();
            sy = Scrn_sy();
        } else {
            sx = rect->right;
            sy = rect->bottom;
        }
        FILE *f = fopen(file_name, "wb");
        if (!f) {
            depth->UnlockRect();
            depth->Release();
            dbgPrintf("IGraph::SaveShot() - Cannot create file %s !!!", file_name);
            return false;
        }
        S_rla_header header;
        memset(&header, 0, sizeof(header));
        header.frame = ShortL2BEndian(1);
        header.num_chan = ShortL2BEndian(3);
        header.chan_bits = ShortL2BEndian(8);
        header.revision = ShortL2BEndian(-2);         // 0xfffe, the RLA format's current revision
        header.window.right = ShortL2BEndian(sx - 1);
        header.active_window.right = header.window.right;
        header.window.top = ShortL2BEndian(sy - 1);
        header.active_window.top = header.window.top;
        strcpy(header.gamma, "2.2");
        strcpy(header.red_pri, "0.670 0.330");
        strcpy(header.green_pri, "0.210 0.710");
        strcpy(header.blue_pri, "0.140 0.080");
        strcpy(header.white_pt, "0.310 0.316");
        strcpy(header.program, "LS3D engine ( Z )");
        strncpy(header.name, file_name, 127);
        strcpy(header.desc, "24bit RGB + 16bit Z-channel");
        strcpy(header.machine, "unknown");
        strcpy(header.user, "unknown");
        char date[16], time[16];
        _strdate(date);
        _strtime(time);
        sprintf(header.date, "%s  %s", date, time);
        sprintf(header.aspect, "%0.3f", (float)sx / sy);
        strcpy(header.chan, "rgb");
        fwrite(&header, sizeof(header), 1, f);
        int *offsets = new int[sy];
        if (!offsets) {
            depth->UnlockRect();
            depth->Release();
            dbgPrintf("IGraph::SaveShot() - Error saving depth !");
            fclose(f);
            return false;
        }
        fwrite(offsets, sizeof(int), sy, f);
        uchar *rle = new uchar[sx * 3];
        float *z = new float[sx];
        uint *colors = new uint[sx];
        locked.pBits = (BYTE *)locked.pBits + (sy - 1) * locked.Pitch;
        depth_locked.pBits = (BYTE *)depth_locked.pBits + (sy - 1) * depth_locked.Pitch;
        uint *pixels;
        if (desc.Format != D3DFMT_A8R8G8B8 && desc.Format != D3DFMT_X8R8G8B8) {
            pixels = colors;
            dbgPrintf("!!IGraph::SaveShot() - WARNING! Converting poor quality 16bit frame buffer to 32bit RLA !");
        }
        for (int y = 0; y < sy; y++) {
            offsets[y] = IntL2BEndian(ftell(f));
            int x;
            switch (desc.Format) {
            case D3DFMT_X1R5G5B5:
            case D3DFMT_A1R5G5B5:
                for (x = 0; x < sx; x++) {
                    ushort p = ((ushort *)locked.pBits)[x];
                    ((uchar *)colors)[x * 4 + 2] = (p >> 7) & 0xf8;
                    ((uchar *)colors)[x * 4 + 1] = (p >> 2) & 0xf8;
                    ((uchar *)colors)[x * 4] = p << 3;
                }
                break;
            default:
                pixels = (uint *)locked.pBits;
                break;
            case D3DFMT_R5G6B5:
                for (x = 0; x < sx; x++) {
                    ushort p = ((ushort *)locked.pBits)[x];
                    ((uchar *)colors)[x * 4 + 2] = (p >> 8) & 0xf8;
                    ((uchar *)colors)[x * 4 + 1] = (p >> 3) & 0xfc;
                    ((uchar *)colors)[x * 4] = p << 3;
                }
                break;
            }
            short len;
            short len_be;
            len = RLE8Encode(pixels, rle, sx, 0xff0000, 16);
            len_be = ShortL2BEndian(len);
            fwrite(&len_be, 2, 1, f);
            fwrite(rle, len, 1, f);
            len = RLE8Encode(pixels, rle, sx, 0xff00, 8);
            len_be = ShortL2BEndian(len);
            fwrite(&len_be, 2, 1, f);
            fwrite(rle, len, 1, f);
            len = RLE8Encode(pixels, rle, sx, 0xff, 0);
            len_be = ShortL2BEndian(len);
            fwrite(&len_be, 2, 1, f);
            fwrite(rle, len, 1, f);
            for (x = 0; x < sx; x++) {
                float d = 1.0f - ((ushort *)depth_locked.pBits)[x] / 65535.0f;
                if (renderState[RS_WBUFFER])
                    d = 1.0f / d;
                z[x] = d * 10000.0f;
            }
            len = RLE8Encode((uint *)z, rle, sx, 0xff000000, 24);
            len_be = ShortL2BEndian(len);
            fwrite(&len_be, 2, 1, f);
            fwrite(rle, len, 1, f);
            len = RLE8Encode((uint *)z, rle, sx, 0xff0000, 16);
            len_be = ShortL2BEndian(len);
            fwrite(&len_be, 2, 1, f);
            fwrite(rle, len, 1, f);
            len = RLE8Encode((uint *)z, rle, sx, 0xff00, 8);
            len_be = ShortL2BEndian(len);
            fwrite(&len_be, 2, 1, f);
            fwrite(rle, len, 1, f);
            len = RLE8Encode((uint *)z, rle, sx, 0xff, 0);
            len_be = ShortL2BEndian(len);
            fwrite(&len_be, 2, 1, f);
            fwrite(rle, len, 1, f);
            locked.pBits = (BYTE *)locked.pBits - locked.Pitch;
            depth_locked.pBits = (BYTE *)depth_locked.pBits - depth_locked.Pitch;
        }
        fseek(f, sizeof(header), SEEK_SET);
        fwrite(offsets, sizeof(int), sy, f);
        fclose(f);
        delete[] offsets;
        delete[] rle;
        delete[] z;
        delete[] colors;
        depth->UnlockRect();
        depth->Release();
    } else {
        S_tga_header header;
        memset(&header, 0, sizeof(header));
        header.type = TGA_TYPE_TRUECOLOR;
        switch (desc.Format) {
        case D3DFMT_R5G6B5:
        case D3DFMT_X1R5G5B5:
        case D3DFMT_A1R5G5B5:
            header.bits_per_pixel = 16;
            break;
        case D3DFMT_R8G8B8:
            header.bits_per_pixel = 24;
            break;
        case D3DFMT_A8R8G8B8:
        case D3DFMT_X8R8G8B8:
            header.bits_per_pixel = 32;
            break;
        }
        header.width = (short)desc.Width;
        header.height = (short)desc.Height;
        if (flags & SAVESHOT_MEMORY) {
            if ((flags & SAVESHOT_DEPTH) && z_buffer) {
                m_pD3DDevice8->GetDepthStencilSurface(&depth);
                if (FAILED(depth->LockRect(&depth_locked, rect, D3DLOCK_READONLY | D3DLOCK_NOSYSLOCK))) {
                    dbgPrintf("!!IGraph::SaveShot() - ERROR! Z-buffer pixel format isn't LOCKABLE !!");
                    return false;
                }
                depth_locked.pBits = (BYTE *)depth_locked.pBits + (header.height - 1) * depth_locked.Pitch;
                for (int y = header.height; y; y--) {
                    memcpy(z_buffer, depth_locked.pBits, header.width * 2);
                    z_buffer = (uchar *)z_buffer + header.width * 2;
                    depth_locked.pBits = (BYTE *)depth_locked.pBits - depth_locked.Pitch;
                }
                depth->UnlockRect();
                depth->Release();
            }
            locked.pBits = (BYTE *)locked.pBits + (header.height - 1) * locked.Pitch;
            if ((flags & SAVESHOT_24BIT) && desc.Format != D3DFMT_R8G8B8) {
                for (int y = header.height; y; y--) {
                    int x;
                    switch (desc.Format) {
                    case D3DFMT_R5G6B5:
                        for (x = 0; x < header.width; x++) {
                            ushort p = ((ushort *)locked.pBits)[x];
                            ((uchar *)name)[x * 3 + 2] = (p >> 8) & 0xf8;
                            ((uchar *)name)[x * 3 + 1] = (p >> 3) & 0xfc;
                            ((uchar *)name)[x * 3] = p << 3;
                        }
                        break;
                    case D3DFMT_X1R5G5B5:
                    case D3DFMT_A1R5G5B5:
                        for (x = 0; x < header.width; x++) {
                            ushort p = ((ushort *)locked.pBits)[x];
                            ((uchar *)name)[x * 3 + 2] = (p >> 7) & 0xf8;
                            ((uchar *)name)[x * 3 + 1] = (p >> 2) & 0xf8;
                            ((uchar *)name)[x * 3] = p << 3;
                        }
                        break;
                    case D3DFMT_A8R8G8B8:
                    case D3DFMT_X8R8G8B8:
                        for (x = 0; x < header.width; x++) {
                            ((uchar *)name)[x * 3] = ((BYTE *)locked.pBits)[x * 4];
                            ((uchar *)name)[x * 3 + 1] = ((BYTE *)locked.pBits)[x * 4 + 1];
                            ((uchar *)name)[x * 3 + 2] = ((BYTE *)locked.pBits)[x * 4 + 2];
                        }
                        break;
                    }
                    name += header.width * 3;
                    locked.pBits = (BYTE *)locked.pBits - locked.Pitch;
                }
            } else {
                for (int y = header.height; y; y--) {
                    memcpy((void *)name, locked.pBits, header.bits_per_pixel / 8 * header.width);
                    name += header.bits_per_pixel / 8 * header.width;
                    locked.pBits = (BYTE *)locked.pBits - locked.Pitch;
                }
            }
        } else {
            FILE *f = fopen(name, "wb");
            if (!f) {
                render_target->Release();
                surface->Release();
                dbgPrintf("IGraph::SaveShot() - Cannot create file %s !!!", name);
                return false;
            }
            fwrite(&header, sizeof(header), 1, f);
            locked.pBits = (BYTE *)locked.pBits + (header.height - 1) * locked.Pitch;
            // A TGA's 16-bit pixels are X1R5G5B5
            if (desc.Format == D3DFMT_R5G6B5) {
                for (int y = header.height; y; y--) {
                    for (int x = header.width; x--; ) {
                        ushort p = ((ushort *)locked.pBits)[x];
                        ((ushort *)locked.pBits)[x] = ((p >> 1) & 0x7fe0) | (p & 0x1f);
                    }
                    fwrite(locked.pBits, 1, header.bits_per_pixel / 8 * header.width, f);
                    locked.pBits = (BYTE *)locked.pBits - locked.Pitch;
                }
            } else {
                for (int y = header.height; y; y--) {
                    fwrite(locked.pBits, 1, header.bits_per_pixel / 8 * header.width, f);
                    locked.pBits = (BYTE *)locked.pBits - locked.Pitch;
                }
            }
            fclose(f);
        }
    }
    surface->UnlockRect();
    surface->Release();
    render_target->Release();
    return true;
}

// KBINIT_* flags
// FUNCTION: LS3DF 0x100716a0
// FUNCTION: LS3DF11 0x1006e730
LS3D_RESULT IGraph::KeyboardInit(uint flags)
{
    KeyboardClose();
    m_KBInitFlags = flags;
    HRESULT hr = m_pDI8->CreateDevice(GUID_SysKeyboard, &m_pDIKeyboard8, NULL);
    if (FAILED(hr)) {
        DX_ERROR(hr, 3786);
        return I3DERR_GENERIC;
    }
    hr = m_pDIKeyboard8->SetDataFormat(&c_dfDIKeyboard);
    if (FAILED(hr)) {
        DX_ERROR(hr, 3789);
        return I3DERR_GENERIC;
    }
    if (m_KBInitFlags & KBINIT_EXCLUSIVE)
        hr = m_pDIKeyboard8->SetCooperativeLevel(m_MainHWnd, DISCL_EXCLUSIVE | DISCL_FOREGROUND);
    else
        hr = m_pDIKeyboard8->SetCooperativeLevel(m_MainHWnd, DISCL_NONEXCLUSIVE | DISCL_FOREGROUND);
    if (FAILED(hr)) {
        DX_ERROR(hr, 3799);
        return I3DERR_GENERIC;
    }
    m_pDIKeyboard8->Acquire();
    m_KeyboardInitIsOK = true;
    UpdateKeyboardData();
    memcpy(m_OldKeyboardData, m_KeyboardData, sizeof(m_KeyboardData));
    m_KBLastKey = 0;
    m_KBLastChar1 = 0;
    m_KBLastChar = 0;
    ClearCharBuffer();
    return I3D_OK;
}

// FUNCTION: LS3DF 0x100717b0
// FUNCTION: LS3DF11 0x1006e840
bool IGraph::IsKeyboardInit()
{
    return m_KeyboardInitIsOK;
}

// FUNCTION: LS3DF 0x100717c0
// FUNCTION: LS3DF11 0x1006e850
void IGraph::KeyboardClose()
{
    if (m_pDIKeyboard8) {
        m_pDIKeyboard8->Unacquire();
        m_pDIKeyboard8->Release();
        m_pDIKeyboard8 = NULL;
    }
    m_KeyboardInitIsOK = false;
}

// Reads the keys, acquiring the keyboard again if it was lost. Ctrl+Alt+Shift+F12 switches the frame rate on or off
// (and F11 another switch) unless the game sets IGRAPH_NO_DEBUG_KEYS.
// FUNCTION: LS3DF 0x100717f0
// FUNCTION: LS3DF11 0x1006e880
LS3D_RESULT IGraph::UpdateKeyboardData()
{
    if (!m_pDIKeyboard8)
        return I3DERR_NOTINITIALIZED;
    memcpy(m_OldKeyboardData, m_KeyboardData, sizeof(m_KeyboardData));
    memset(m_KeyboardData, 0, sizeof(m_KeyboardData));
    if (FAILED(m_pDIKeyboard8->GetDeviceState(sizeof(m_KeyboardData), m_KeyboardData))) {
        while (m_pDIKeyboard8->Acquire() == DIERR_INPUTLOST)
            ProcessWinMessages();
        if (FAILED(m_pDIKeyboard8->GetDeviceState(sizeof(m_KeyboardData), m_KeyboardData))) {
            memset(m_KeyboardData, 0, sizeof(m_KeyboardData));
            return I3D_OK;
        }
    } else if (!(m_InitDesc.flags & IGRAPH_NO_DEBUG_KEYS) && (m_KeyboardData[DIK_LSHIFT] & 0x80) &&
            (m_KeyboardData[DIK_LMENU] & 0x80) && (m_KeyboardData[DIK_LCONTROL] & 0x80)) {
        if ((m_KeyboardData[DIK_F12] & 0x80) && !(m_OldKeyboardData[DIK_F12] & 0x80))
            m_ShowFPS = !m_ShowFPS;
        if ((m_KeyboardData[DIK_F11] & 0x80) && !(m_OldKeyboardData[DIK_F11] & 0x80))
            m_F11Toggle = !m_F11Toggle;
    }
    return I3D_OK;
}

// Takes the oldest character typed out of the buffer
// FUNCTION: LS3DF 0x10071910
// FUNCTION: LS3DF11 0x1006e9a0
uint IGraph::ReadCharBuffer()
{
    memmove(m_KeyBuffer, m_KeyBuffer + 1, sizeof(m_KeyBuffer) - sizeof(m_KeyBuffer[0]));
    m_KeyBuffer[IGRAPH_KEY_BUFFER_SIZE - 1] = 0;
    return m_KeyBuffer[0];
}

// FUNCTION: LS3DF 0x10071940
// FUNCTION: LS3DF11 0x1006e9d0
void IGraph::ClearCharBuffer()
{
    memset(m_KeyBuffer, 0, sizeof(m_KeyBuffer));
}

// The key pressed since the last update (a DIK_* code), not counting shift, control and alt. ReadChar then gives
// its character.
// FUNCTION: LS3DF 0x10071960
// FUNCTION: LS3DF11 0x1006e9f0
uint IGraph::ReadKey()
{
    if (m_KBInitFlags & KBINIT_WINMESSAGES) {
        uint key = m_KBLastKey;
        m_KBLastKey = 0;
        m_KBLastChar = m_KBLastChar1;
        m_KBLastChar1 = 0;
        return key;
    }
    for (int i = 0; i < IGRAPH_NUM_KEYS; i++) {
        if (!(m_KeyboardData[i] & 0x80) || m_OldKeyboardData[i])
            continue;
        if (i == DIK_LCONTROL || i == DIK_RCONTROL || i == DIK_LSHIFT || i == DIK_RSHIFT || i == DIK_LMENU ||
                i == DIK_RMENU)
            continue;
        m_KBLastChar = TranslateKey(i, GetShiftKeys(false) & (SKEY_SHIFT | SKEY_CTRL | SKEY_ALT));
        return i;
    }
    return 0;
}

// FUNCTION: LS3DF 0x10071a10
// FUNCTION: LS3DF11 0x1006eaa0
uint IGraph::ReadChar()
{
    uint c = m_KBLastChar;
    m_KBLastChar = 0;
    return c;
}

// FUNCTION: LS3DF 0x10071a30
// FUNCTION: LS3DF11 0x1006eac0
bool IGraph::TestKey(uchar key)
{
    return m_KeyboardData[key] >> 7;
}

// The keys ReadKeys reports, at most IGRAPH_READ_KEYS_MAX
// FUNCTION: LS3DF 0x10071a50
// FUNCTION: LS3DF11 0x1006eae0
LS3D_RESULT IGraph::DefineKeys(const char *keys, uint count)
{
    if (!keys || count > IGRAPH_READ_KEYS_MAX)
        return I3DERR_INVALIDPARAMS;
    memset(m_ReadKeysBuffer, 0, sizeof(m_ReadKeysBuffer));
    memcpy(m_ReadKeysBuffer, keys, count);
    return I3D_OK;
}

// A bit for each key DefineKeys gave that is down
// FUNCTION: LS3DF 0x10071aa0
// FUNCTION: LS3DF11 0x1006eb30
__int64 IGraph::ReadKeys()
{
    ulong keys = 0;
    for (int i = 0; i < IGRAPH_READ_KEYS_MAX; i++) {
        if (m_ReadKeysBuffer[i] > 0 && (m_KeyboardData[m_ReadKeysBuffer[i]] & 0x80))
            keys |= (ulong)1 << i;
    }
    return keys;
}

// FUNCTION: LS3DF 0x10071af0
// FUNCTION: LS3DF11 0x1006eb80
bool IGraph::KeyShift()
{
    if ((m_KeyboardData[DIK_LSHIFT] & 0x80) || (m_KeyboardData[DIK_RSHIFT] & 0x80))
        return true;
    return false;
}

// FUNCTION: LS3DF 0x10071b10
// FUNCTION: LS3DF11 0x1006eba0
bool IGraph::KeyCtrl()
{
    if ((m_KeyboardData[DIK_LCONTROL] & 0x80) || (m_KeyboardData[DIK_RCONTROL] & 0x80))
        return true;
    return false;
}

// FUNCTION: LS3DF 0x10071b30
// FUNCTION: LS3DF11 0x1006ebc0
bool IGraph::KeyAlt()
{
    if ((m_KeyboardData[DIK_LMENU] & 0x80) || (m_KeyboardData[DIK_RMENU] & 0x80))
        return true;
    return false;
}

// SKEY_*, with the left and right keys' own bits
// FUNCTION: LS3DF 0x10071b50
// FUNCTION: LS3DF11 0x1006ebe0
uint IGraph::GetShiftKeys(bool update)
{
    if (update)
        UpdateKeyboardData();
    uint keys = 0;
    if (KeyShift()) {
        keys = SKEY_SHIFT;
        if (m_KeyboardData[DIK_LSHIFT] & 0x80)
            keys |= SKEY_LSHIFT;
        if (m_KeyboardData[DIK_RSHIFT] & 0x80)
            keys |= SKEY_RSHIFT;
    }
    if (KeyCtrl()) {
        keys |= SKEY_CTRL;
        if (m_KeyboardData[DIK_LCONTROL] & 0x80)
            keys |= SKEY_LCTRL;
        if (m_KeyboardData[DIK_RCONTROL] & 0x80)
            keys |= SKEY_RCTRL;
    }
    if (KeyAlt()) {
        keys |= SKEY_ALT;
        if (m_KeyboardData[DIK_LMENU] & 0x80)
            keys |= SKEY_LALT;
        if (m_KeyboardData[DIK_RMENU] & 0x80)
            keys |= SKEY_RALT;
    }
    return keys;
}

// A key's character, shifted with SKEY_SHIFT
// FUNCTION: LS3DF 0x10071c00
// FUNCTION: LS3DF11 0x1006ec90
uchar IGraph::TranslateKey(uchar key, uint shift_keys)
{
    for (S_key_char *p = key_table; p->key; p++) {
        if (p->key == key)
            return shift_keys & SKEY_SHIFT ? p->shift_c : p->c;
    }
    return 0;
}

// The key's name from DirectInput, a wide string
// FUNCTION: LS3DF 0x10071c40
// FUNCTION: LS3DF11 0x1006ecd0
const char *IGraph::GetKeyName(int key)
{
    if (!m_pDIKeyboard8)
        return NULL;
    memset(&m_KeyNameDesc, 0, sizeof(m_KeyNameDesc));
    m_KeyNameDesc.diph.dwSize = sizeof(m_KeyNameDesc);
    m_KeyNameDesc.diph.dwHeaderSize = sizeof(m_KeyNameDesc.diph);
    m_KeyNameDesc.diph.dwObj = key;
    m_KeyNameDesc.diph.dwHow = DIPH_BYOFFSET;
    return m_pDIKeyboard8->GetProperty(DIPROP_KEYNAME, &m_KeyNameDesc.diph) ? NULL : (const char *)m_KeyNameDesc.wsz;
}

// MOUSEMODE_*. Switching from the cursor to relative movement waits for the buttons to be released.
// FUNCTION: LS3DF 0x10071ca0
// FUNCTION: LS3DF11 0x1006ed30
LS3D_RESULT IGraph::MouseInit(uint mode)
{
    if (mode == MOUSEMODE_NONE)
        return (LS3D_RESULT)m_MouseMode;
    if (m_pDIMouse8 && m_MouseMode == MOUSEMODE_CURSOR && mode == MOUSEMODE_EXCLUSIVE) {
        do {
            ProcessWinMessages();
            UpdateMouseData();
        } while ((m_MouseData.rgbButtons[0] & 0x80) || (m_MouseData.rgbButtons[1] & 0x80) ||
            (m_MouseData.rgbButtons[2] & 0x80));
    }
    MouseClose();
    HRESULT hr = m_pDI8->CreateDevice(GUID_SysMouse, &m_pDIMouse8, NULL);
    if (FAILED(hr)) {
        DX_ERROR(hr, 4451);
        return I3DERR_GENERIC;
    }
    m_MouseCaps.dwSize = sizeof(m_MouseCaps);
    m_pDIMouse8->GetCapabilities(&m_MouseCaps);
    hr = m_pDIMouse8->SetDataFormat(&c_dfDIMouse);
    if (FAILED(hr)) {
        DX_ERROR(hr, 4460);
        return I3DERR_GENERIC;
    }
    if (mode == MOUSEMODE_CURSOR)
        hr = m_pDIMouse8->SetCooperativeLevel(m_MainHWnd, DISCL_NONEXCLUSIVE | DISCL_FOREGROUND);
    else
        hr = m_pDIMouse8->SetCooperativeLevel(m_MainHWnd, DISCL_EXCLUSIVE | DISCL_FOREGROUND);
    if (FAILED(hr)) {
        DX_ERROR(hr, 4470);
        return I3DERR_GENERIC;
    }
    m_pDIMouse8->Acquire();
    m_MouseMode = mode;
    m_MouseInitIsOK = true;
    return I3D_OK;
}

// FUNCTION: LS3DF 0x10071dc0
// FUNCTION: LS3DF11 0x1006ee50
bool IGraph::IsMouseInit()
{
    return m_MouseInitIsOK;
}

// FUNCTION: LS3DF 0x10071dd0
// FUNCTION: LS3DF11 0x1006ee60
void IGraph::MouseClose()
{
    if (m_pDIMouse8) {
        m_pDIMouse8->Unacquire();
        m_pDIMouse8->Release();
        m_pDIMouse8 = NULL;
    }
    // Before the memset: VC6 schedules the mode's store among the memset's
    m_MouseMode = MOUSEMODE_NONE;
    memset(&m_MouseData, 0, sizeof(m_MouseData));
    m_MouseInitIsOK = false;
}

// Reads the mouse. With the cursor, the window's position is computed but not used.
// FUNCTION: LS3DF 0x10071e20
// FUNCTION: LS3DF11 0x1006eeb0
LS3D_RESULT IGraph::UpdateMouseData()
{
    if (!m_pDIMouse8)
        return I3DERR_NOTINITIALIZED;
    if (FAILED(m_pDIMouse8->GetDeviceState(sizeof(m_MouseData), &m_MouseData))) {
        m_pDIMouse8->Acquire();
        if (FAILED(m_pDIMouse8->GetDeviceState(sizeof(m_MouseData), &m_MouseData))) {
            memset(&m_MouseData, 0, sizeof(m_MouseData));
            return I3DERR_GENERIC;
        }
    }
    // No wheel, the third axis
    if (m_MouseCaps.dwAxes < 3)
        m_MouseData.lZ = 0;
    if (m_MouseMode == MOUSEMODE_CURSOR) {
        POINT pt;
        GetCursorPos(&pt);
        RECT rc;
        if (m_InitDesc.flags & IGRAPH_CHILD_WINDOW)
            GetWindowRect(m_ChildHWnd, &rc);
        else if (m_InitDesc.flags & IGRAPH_FULLSCREEN)
            SetRect(&rc, 0, 0, Scrn_sx(), Scrn_sy());
        else {
            GetWindowRect(m_MainHWnd, &rc);
            int frame_x = GetSystemMetrics(SM_CXFIXEDFRAME);
            int frame_y = GetSystemMetrics(SM_CYFIXEDFRAME);
            int caption = GetSystemMetrics(SM_CYCAPTION);
            int menu = m_InitDesc.flags & IGRAPH_MENU ? GetSystemMetrics(SM_CYMENU) : 0;
        }
    } else {
        m_MousePos.x += m_MouseData.lX;
        m_MousePos.y += m_MouseData.lY;
    }
    if (m_LeftHandedMouse) {
        BYTE b = m_MouseData.rgbButtons[0];
        m_MouseData.rgbButtons[0] = m_MouseData.rgbButtons[1];
        m_MouseData.rgbButtons[1] = b;
    }
    return I3D_OK;
}

// FUNCTION: LS3DF 0x10071f90
// FUNCTION: LS3DF11 0x1006f020
int IGraph::Mouse_rx()
{
    return m_MouseData.lX;
}

// FUNCTION: LS3DF 0x10071fa0
// FUNCTION: LS3DF11 0x1006f030
int IGraph::Mouse_ry()
{
    return m_MouseData.lY;
}

// FUNCTION: LS3DF 0x10071fb0
// FUNCTION: LS3DF11 0x1006f040
int IGraph::Mouse_rz()
{
    return m_MouseData.lZ;
}

// The position is the client area's; in a window the cursor goes to the screen position
// FUNCTION: LS3DF 0x10071fc0
// FUNCTION: LS3DF11 0x1006f050
void IGraph::SetMousePos(int x, int y)
{
    m_MousePos.x = x;
    m_MousePos.y = y;
    if (!(m_InitDesc.flags & IGRAPH_FULLSCREEN)) {
        RECT rc;
        if (m_InitDesc.flags & IGRAPH_CHILD_WINDOW)
            GetWindowRect(m_ChildHWnd, &rc);
        else {
            GetWindowRect(m_MainHWnd, &rc);
            int frame_x = GetSystemMetrics(SM_CXFIXEDFRAME);
            int frame_y = GetSystemMetrics(SM_CYFIXEDFRAME);
            int caption = GetSystemMetrics(SM_CYCAPTION);
            int menu = m_InitDesc.flags & IGRAPH_MENU ? GetSystemMetrics(SM_CYMENU) : 0;
            rc.left += frame_x;
            rc.top += menu + caption + frame_y;
        }
        m_MousePos.x += rc.left;
        m_MousePos.y += rc.top;
    }
    if (m_MouseMode == MOUSEMODE_CURSOR)
        SetCursorPos(m_MousePos.x, m_MousePos.y);
}

// FUNCTION: LS3DF 0x100720a0
// FUNCTION: LS3DF11 0x1006f130
int IGraph::Mouse_x()
{
    return m_MousePos.x;
}

// FUNCTION: LS3DF 0x100720b0
// FUNCTION: LS3DF11 0x1006f140
int IGraph::Mouse_y()
{
    return m_MousePos.y;
}

// MBUT_*
// FUNCTION: LS3DF 0x100720c0
// FUNCTION: LS3DF11 0x1006f150
uint IGraph::GetMouseButtons()
{
    uint buttons = 0;
    if (m_MouseData.rgbButtons[0] & 0x80)
        buttons = MBUT_LEFT;
    if (m_MouseData.rgbButtons[2] & 0x80)
        buttons |= MBUT_MIDDLE;
    if (m_MouseData.rgbButtons[1] & 0x80)
        buttons |= MBUT_RIGHT;
    return buttons;
}

// FUNCTION: LS3DF 0x100720f0
// FUNCTION: LS3DF11 0x1006f180
void IGraph::NullTimer()
{
    m_InternalTimer = timeGetTime();
}

// The time since the last call, at least min_time (it sleeps for the rest) and at most max_time if that is set
// FUNCTION: LS3DF 0x10072100
// FUNCTION: LS3DF11 0x1006f190
uint IGraph::GetTimer(uint min_time, uint max_time)
{
    uint last = m_InternalTimer;
    NullTimer();
    uint time = m_InternalTimer - last;
    if (time < min_time) {
        uint rest = min_time - time;
        Sleep(rest);
        m_InternalTimer += rest;
        return min_time;
    }
    if (max_time > 0 && time > max_time)
        time = max_time;
    return time;
}

// The maps directory the last map was found in (PC only, names guessed)
// GLOBAL: LS3DF 0x101c59d8
// GLOBAL: LS3DF11 0x101c2ad8
char m_LastMapDir[256] = {0};
// GLOBAL: LS3DF 0x101c5ad8
// GLOBAL: LS3DF11 0x101c2bd8
bool m_LastMapDirOK = false;
// 0x108 unreferenced bytes after it, with no name anywhere; the name and the type are guesses (a zero-initialized object
// of 0x108 bytes in 8-byte alignment)
// GLOBAL: LS3DF 0x101c5ae0
// GLOBAL: LS3DF11 0x101c2be0
char unknown_101c5ae0[0x108] = {0};

// Finds a map file: as named if the name has a path, else in the directory the last one was found in, else in the
// maps directories, the last added first. Returns the full name, or an empty string. (PC only, name guessed)
// FUNCTION: LS3DF 0x10072150
// FUNCTION: LS3DF11 0x1006f1e0
C_string m_SearchFullNameInList(C_list<char *> *list, const char *name)
{
    WIN32_FIND_DATA fd;
    if (strchr(name, '\\')) {
        HANDLE h = FindFirstFile(name, &fd);
        if (h != INVALID_HANDLE_VALUE) {
            FindClose(h);
            return name;
        }
    }
    char path[256];
    if (m_LastMapDirOK) {
        strcpy(path, m_LastMapDir);
        strcat(path, name);
        HANDLE h = FindFirstFile(path, &fd);
        if (h != INVALID_HANDLE_VALUE) {
            FindClose(h);
            return path;
        }
    }
    for (int i = list->size(); i--; ) {
        const char *dir = (*list)[i];
        strcpy(path, dir);
        strcat(path, name);
        HANDLE h = FindFirstFile(path, &fd);
        if (h != INVALID_HANDLE_VALUE) {
            FindClose(h);
            strcpy(m_LastMapDir, dir);
            m_LastMapDirOK = true;
            return path;
        }
    }
    m_LastMapDirOK = false;
    return NULL;
}

// Adds a directory to the list, with a backslash at its end, and with recursive its subdirectories too
// FUNCTION: LS3DF 0x100723e0
// FUNCTION: LS3DF11 0x1006f470
LS3D_RESULT m_AddNameToList(C_list<char *> *list, const char *name, bool recursive)
{
    // s before len: it gives the backslash's stores [len + s] rather than [s + len], as VC6 orders an address's
    // registers by its allocator's live-range ids, which follow first appearance
    char *s = NULL;
    int len = strlen(name);
    s = new char[len + 2];
    if (!s) {
        dbgPrintf(" !! Out of memory !! \tI3D_driver::m_AddNameToList()");
        return I3DERR_OUTOFMEM;
    }
    strcpy(s, name);
    if (name[len - 1] != '\\') {
        s[len] = '\\';
        s[len + 1] = 0;
    }
    list->push_back(s);
    if (recursive) {
        char path[256];
        WIN32_FIND_DATA fd;
        strcpy(path, name);
        strcat(path, "\\*.*");
        HANDLE h = FindFirstFile(path, &fd);
        if (h == INVALID_HANDLE_VALUE) {
            dbgPrintf("Could not open current directory %s  \tI3D_driver::m_AddNameToList()", name);
            return I3D_OK;
        }
        do {
            if (fd.cFileName[0] != '.' && (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) {
                strcpy(path, name);
                strcat(path, "\\");
                strcat(path, fd.cFileName);
                m_AddNameToList(list, path, true);
            }
        } while (FindNextFile(h, &fd));
        FindClose(h);
    }
    return I3D_OK;
}

// Removes every name of the list that contains the text. Nothing calls it: the linker drops its copy.
LS3D_RESULT m_DeleteNameList(C_list<char *> *list, const char *text)
{
    for (int i = list->size(); i; ) {
        char *name = (*list)[--i];
        if (strstr(name, text)) {
            delete[] name;
            list->erase(i);
        }
    }
    return I3D_OK;
}

// Frees the names of the list and the list. Nothing calls it: the linker drops its copy.
LS3D_RESULT m_ClearNameList(C_list<char *> *list)
{
    for (int i = list->size(); i; )
        delete[] (*list)[--i];
    list->clear();
    return I3D_OK;
}

// FUNCTION: LS3DF 0x100725f0
// FUNCTION: LS3DF11 0x1006f680
LS3D_RESULT IGraph::AddMapsDir(const char *dir, bool recursive)
{
    return m_AddNameToList(&m_MapsList, dir, recursive);
}

// Removes every directory whose name contains dir
// FUNCTION: LS3DF 0x10072610
// FUNCTION: LS3DF11 0x1006f6a0
LS3D_RESULT IGraph::DeleteMapsDir(const char *dir)
{
    for (int i = m_MapsList.size(); i; ) {
        char *name = m_MapsList[--i];
        if (strstr(name, dir)) {
            delete[] name;
            m_MapsList.erase(i);
        }
    }
    return I3D_OK;
}

// FUNCTION: LS3DF 0x10072670
// FUNCTION: LS3DF11 0x1006f700
void IGraph::ClearMapDirs()
{
    for (int i = m_MapsList.size(); i; )
        delete[] m_MapsList[--i];
    m_MapsList.clear();
}

// FUNCTION: LS3DF 0x100726d0
// FUNCTION: LS3DF11 0x1006f760
ITexture **IGraph::GetCachedTextures()
{
    return &m_CachedTextureList[0];
}

// FUNCTION: LS3DF 0x100726e0
// FUNCTION: LS3DF11 0x1006f770
uint IGraph::GetCachedTextureCnt()
{
    return m_CachedTextureList.size();
}

// FUNCTION: LS3DF 0x100726f0
// FUNCTION: LS3DF11 0x1006f780
ITexture **IGraph::GetUncachedTextures()
{
    return &m_UncachedTextureList[0];
}

// FUNCTION: LS3DF 0x10072700
// FUNCTION: LS3DF11 0x1006f790
uint IGraph::GetUncachedTextureCnt()
{
    return m_UncachedTextureList.size();
}

// FUNCTION: LS3DF 0x10072710
// FUNCTION: LS3DF11 0x1006f7a0
bool IGraph::SetGammaRamp(LS3DGAMMARAMP *ramp, uint flags)
{
    if (!(m_HardwareCaps & HWCAPS_GAMMA))
        return false;
    // D3DSGR_CALIBRATE when flags is set
    m_pD3DDevice8->SetGammaRamp(flags != 0, (const D3DGAMMARAMP *)ramp);
    return true;
}

// FUNCTION: LS3DF 0x10072750
// FUNCTION: LS3DF11 0x1006f7e0
bool IGraph::GetGammaRamp(LS3DGAMMARAMP *ramp)
{
    if (!(m_HardwareCaps & HWCAPS_GAMMA))
        return false;
    m_pD3DDevice8->GetGammaRamp((D3DGAMMARAMP *)ramp);
    if (m_HardwareCaps & HWCAPS_GAMMA8) {
        for (int i = sizeof(ramp->red) / sizeof(*ramp->red); i--; ) {
            ramp->red[i] |= ramp->red[i] << 8;
            ramp->green[i] |= ramp->green[i] << 8;
            ramp->blue[i] |= ramp->blue[i] << 8;
        }
    }
    return true;
}

// Scales a 24- or 32-bit image to dst_sx * dst_sy into *dst (allocated if NULL). With filter, a smaller image averages
// the area each pixel covers (an empty area gives magenta); otherwise, and when enlarging, the nearest pixel is taken.
// The interior of the area advances its offset twice per pixel, as the original does. The row below the area has an
// offset variable of its own; which of the five offsets had their own variables is a guess among equal groupings.
// FUNCTION: LS3DF 0x100727d0
// FUNCTION: LS3DF11 0x1006f860
bool IGraph::ResizeImage(int sx, int sy, uint pitch, uchar *src, int dst_sx, int dst_sy, uint dst_pitch, uchar **dst,
    uint bpp, int filter)
{
    if (bpp != 4 && bpp != 3)
        dbgPrintf("IGraph::ResizeImage() - ERROR!! Stride must be 3 ( 24bit image ) or 4 ( 32bit image ) !!");
    if (!*dst) {
        *dst = new uchar[dst_sx * dst_sy * bpp];
        if (!*dst)
            return false;
    }
    uchar *d = *dst;
    if (filter && sx >= dst_sx && sy >= dst_sy) {
        float x_ratio = (float)(sx - 1) / dst_sx;
        float y_ratio = (float)(sy - 1) / dst_sy;
        for (int y = 0; y < dst_sy; y++) {
            for (int x = 0; x < dst_sx; x++) {
                float fy0 = y * y_ratio;
                float fy1 = (y + 1) * y_ratio;
                int iy0 = (int)fy0 + 1;
                int iy1 = (int)fy1;
                float r = 0, g = 0, b = 0, a = 0, weight = 0;
                float wy0, wy1;
                if (iy0 > iy1) {
                    wy0 = fy1 - fy0;
                    wy1 = 0;
                } else {
                    wy0 = iy0 - fy0;
                    wy1 = fy1 - iy1;
                }
                int rows = max(0, iy1 - iy0);
                float fx0 = x * x_ratio;
                float fx1 = (x + 1) * x_ratio;
                int ix0 = (int)fx0 + 1;
                int ix1 = (int)fx1;
                float wx0, wx1;
                if (ix0 > ix1) {
                    wx0 = fx1 - fx0;
                    wx1 = 0;
                } else {
                    wx0 = ix0 - fx0;
                    wx1 = fx1 - ix1;
                }
                int cols = max(0, ix1 - ix0);
                uint pos;
                int i, j;
                // the row above the whole rows
                if (wy0 > MRG_ZERO) {
                    pos = (iy0 - 1) * pitch + (ix0 - 1) * bpp;
                    if (wx0 > MRG_ZERO) {
                        r += src[pos] * wx0 * wy0;
                        g += src[pos + 1] * wx0 * wy0;
                        b += src[pos + 2] * wx0 * wy0;
                        if (bpp == 4)
                            a += src[pos + 3] * wx0 * wy0;
                        weight += wx0 * wy0;
                    }
                    if (cols > 0) {
                        for (i = 1; i <= cols; i++) {
                            r += src[pos + i * bpp] * wy0;
                            g += src[pos + i * bpp + 1] * wy0;
                            b += src[pos + i * bpp + 2] * wy0;
                            if (bpp == 4)
                                a += src[pos + i * bpp + 3] * wy0;
                        }
                        weight += cols * wy0;
                    }
                    if (wx1 > MRG_ZERO) {
                        r += src[pos + (cols + 1) * bpp] * wx1 * wy0;
                        g += src[pos + (cols + 1) * bpp + 1] * wx1 * wy0;
                        b += src[pos + (cols + 1) * bpp + 2] * wx1 * wy0;
                        if (bpp == 4)
                            a += src[pos + (cols + 1) * bpp + 3] * wx1 * wy0;
                        weight += wx1 * wy0;
                    }
                }
                // the whole rows
                if (rows > 0) {
                    if (wx0 > MRG_ZERO) {
                        for (j = 0; j < rows; j++) {
                            pos = (iy0 + j) * pitch + (ix0 - 1) * bpp;
                            r += src[pos] * wx0;
                            g += src[pos + 1] * wx0;
                            b += src[pos + 2] * wx0;
                            if (bpp == 4)
                                a += src[pos + 3] * wx0;
                        }
                        weight += rows * wx0;
                    }
                    if (cols > 0) {
                        for (j = 0; j < rows; j++) {
                            for (i = 0; i < cols; i++) {
                                pos = (iy0 + j) * pitch + (ix0 + i) * bpp;
                                r += src[pos + i * bpp];
                                g += src[pos + i * bpp + 1];
                                b += src[pos + i * bpp + 2];
                                if (bpp == 4)
                                    a += src[pos + i * bpp + 3];
                            }
                        }
                        weight += cols * rows;
                    }
                    if (wx1 > MRG_ZERO) {
                        for (j = 0; j < rows; j++) {
                            pos = (iy0 + j) * pitch + (ix0 + cols) * bpp;
                            r += src[pos] * wx1;
                            g += src[pos + 1] * wx1;
                            b += src[pos + 2] * wx1;
                            if (bpp == 4)
                                a += src[pos + 3] * wx1;
                        }
                        weight += rows * wx1;
                    }
                }
                // the row below them
                if (wy1 > MRG_ZERO) {
                    uint pos1 = (iy0 + rows) * pitch + (ix0 - 1) * bpp;
                    if (wx0 > MRG_ZERO) {
                        r += src[pos1] * wx0 * wy1;
                        g += src[pos1 + 1] * wx0 * wy1;
                        b += src[pos1 + 2] * wx0 * wy1;
                        if (bpp == 4)
                            a += src[pos1 + 3] * wx0 * wy1;
                        weight += wx0 * wy1;
                    }
                    if (cols > 0) {
                        for (i = 1; i <= cols; i++) {
                            r += src[pos1 + i * bpp] * wy1;
                            g += src[pos1 + i * bpp + 1] * wy1;
                            b += src[pos1 + i * bpp + 2] * wy1;
                            if (bpp == 4)
                                a += src[pos1 + i * bpp + 3] * wy1;
                        }
                        weight += cols * wy1;
                    }
                    if (wx1 > MRG_ZERO) {
                        r += src[pos1 + (cols + 1) * bpp] * wx1 * wy1;
                        g += src[pos1 + (cols + 1) * bpp + 1] * wx1 * wy1;
                        b += src[pos1 + (cols + 1) * bpp + 2] * wx1 * wy1;
                        if (bpp == 4)
                            a += src[pos1 + (cols + 1) * bpp + 3] * wx1 * wy1;
                        weight += wx1 * wy1;
                    }
                }
                if (weight <= MRG_ZERO) {
                    r = 255;
                    g = 0;
                    b = 255;
                    a = 255;
                } else {
                    r /= weight;
                    g /= weight;
                    b /= weight;
                    a /= weight;
                }
                d[0] = FloatToInt(r);
                d[1] = FloatToInt(g);
                d[2] = FloatToInt(b);
                if (bpp == 4)
                    d[3] = FloatToInt(a);
                d += bpp;
            }
            d += dst_pitch - dst_sx * bpp;
        }
    } else {
        float x_ratio = (float)sx / dst_sx;
        float y_ratio = (float)sy / dst_sy;
        for (int y = 0; y < dst_sy; y++) {
            for (int x = 0; x < dst_sx; x++) {
                memcpy(d, src + (int)(y * y_ratio) * pitch + (int)(x * x_ratio) * bpp, bpp);
                d += bpp;
            }
            d += dst_pitch - dst_sx * bpp;
        }
    }
    return true;
}
