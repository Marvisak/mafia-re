#pragma once

#include "Main.h"

#include <vector>

#include "I3D/I3d_math.h"

class GM_Component;
class I3D_camera;
class I3D_sound;
class ITexture;

// GM_Menu::flags (the names are ours: by value where the meaning isn't known yet)
#define MENUF_DRAW_PARENT 0x10000       // Draw draws the parent first, under it; set by the constructor
#define MENUF_UNKNOWN_80000 0x80000     // the main menu's, and the menus' it opens (not the quit question's); unread
#define MENUF_INVENTORY_CLOSES 0x100000 // ExecuteMenu reads the controls: the inventory's acts as Escape

// GM_Menu::Draw's flags, which reach the components' Draw (the names are ours)
#define MENUDRAW_ALL 0xffffffff
#define MENUDRAW_PASSED 0xff000000      // BaseDraw: the bits every child gets; the others only where its flags have them
#define MENUDRAW_CURSOR 0x10000000      // the cursor's blink: cleared for the second's last 300 ms
#define MENUDRAW_ACTIVE_MENU 0x40000000 // cleared for the parent menu: a window's title bar is lit only in the active
                                        // menu

// Tick's buttons, which reach the components' Mouse: the buttons down, those pressed shifted by 4 and those released by
// 8, IGraph's bits (the names are ours)
#define MENUMOUSE_LEFT 0x1
#define MENUMOUSE_LEFT_PRESSED 0x10
#define MENUMOUSE_LEFT_RELEASED 0x100

// RectangleBB's style (the names are ours): the bits that sink its outer and its inner border, lit at the bottom right
// instead of the top left
#define BEVEL_RAISED 0x0
#define BEVEL_OUTER_SUNK 0x1
#define BEVEL_INNER_SUNK 0x2

// SetCameraTargetID's ids besides those of the main menu's items, which _GM_MainMenuTargets gives a frame each (the
// names are ours)
#define MENUCAM_NONE 0                  // the scene's camera where it is
#define MENUCAM_START ((uint)-1)        // the frame "camera_start", where the main menu opens

// The items whose ids _GM_MainMenuTargets gives a camera frame: the main menu's, tables\menu\mainmenu.mnu, and
// mainmenurac.mnu with Racing (the names are ours, after their texts), and the racing menu's (g_m_race.cpp's)
#define MAINMENU_ITEM_INTRO 990101
#define MAINMENU_ITEM_TUTORIAL 990102
#define MAINMENU_ITEM_NEW_GAME 990103
#define MAINMENU_ITEM_LOAD_GAME 990104
#define MAINMENU_ITEM_FREE_RIDE 990105
#define MAINMENU_ITEM_FREE_RIDE_EXTREME 990106
#define MAINMENU_ITEM_RACING 990107     // mainmenurac's only
#define MAINMENU_ITEM_MULTIPLAYER 990108 // in neither menu, though it has a camera frame and a case in OnClick
#define MAINMENU_ITEM_CARCYCLOPEDIA 990109
#define MAINMENU_ITEM_OPTIONS 990110
#define MAINMENU_ITEM_CREDITS 990111
#define MAINMENU_ITEM_CHANGE_PROFILE 990112
#define MAINMENU_ITEM_QUIT 990113
#define RACING_SINGLE_RACE 0xf1ccb
#define RACING_CHAMPIONSHIP 0xf1ccc     // also the camera frame "champion_pos" of the championship's menus
#define RACING_UNUSED 0xf1ccd           // not in the menu, the code is PS2's
#define RACING_EXIT 0xf1cd0

// Triangle's directions, where its point is (the names are ours)
#define TRIANGLE_UP 0
#define TRIANGLE_DOWN 1
#define TRIANGLE_RIGHT 2
#define TRIANGLE_LEFT 3

// The components' drawing (PS2's, global functions of g_menu.cpp): a line from x, y to x + sx, y + sy in the color, a
// rectangle's outline in the color, the rectangle filled with the texture (none for the color alone) in the color, its
// part from the left, 0 to 1 of the width, filled with as much of the texture (the progress bar's), and a triangle in
// the rectangle in the color, its point in the middle of the side of the direction (TRIANGLE_*), the opposite side its
// base
void Line(float x, float y, float sx, float sy, uint color);
void Rectangle(float x, float y, float sx, float sy, uint color);
void RectangleFilled(float x, float y, float sx, float sy, uint color, ITexture *texture);
void RectangleProgress(float x, float y, float sx, float sy, uint color, float part, ITexture *texture);
void Triangle(float x, float y, float sx, float sy, uint direction, uint color);
// A bevelled frame on the rectangle (PS2's, a global function of g_menu.cpp, 0x5e91b0): an outer border on its edges
// and an inner one a pixel inside, each a line list lit at the top left (0x3fffffff, the bottom and right 0xaf000000),
// or the other way round where the style (BEVEL_*) sinks it. PS2's RectangleBB__FffffUi; the PC's takes the style in
// ecx (/Gr) and pops the four floats (ret 0x10).
void RectangleBB(float x, float y, float sx, float sy, uint style);
// Sets IGraph's viewport, clipped to the screen, and turns the z-buffer off (PS2's, a global function of g_menu.cpp)
void SetViewport(int x, int y, int sx, int sy);

// An item of a menu's definition, tables\menu\<name>.mnu (PS2's name; the members' names are ours), 0x20 bytes: what a
// component's constructor reads
struct GM_DesignStruct
{
    uint id;                            // the component's id
    uint type;                          // its factory's (G_FactoryItem::type), four letters ('pbar', 'upup')
    float x, y, sx, sy;                 // 0x8, on a screen of 800x600 (menuScreenScale)
    uint text_id;                       // 0x18, of the text database
    uint flags;                         // 0x1c, the component's (COMPF_*)
};

// A component's factory (PS2's names; the members' names are ours): G_Factory<T> is one for each component's class, a
// global the file's initializer registers
struct G_FactoryItem
{
    // A component of the class, the parent's child
    GM_Component *(*Make)(GM_DesignStruct *design, GM_Component *parent);
    // A copy of a component of the class
    GM_Component *(*MakeDup)(GM_Component *component);
    uint type;                          // 0x8, the class's GetType
    G_FactoryItem *next;                // 0xc
};

// The components' factories (PS2's names)
class G_GlobalFactory
{
public:
    // Empty, but declared: the global's initializer is the file's second (the original's, g_menu.cpp)
    G_GlobalFactory() {}
    void Register(G_FactoryItem *item)
    {
        item->next = first;
        first = item;
    }
    // A component of that type, NULL where no factory has it (PS2's asserts there; the name is ours). The type is a
    // parameter of its own: through the design, VC6 computes the design's address before the search, the original at
    // the call.
    static GM_Component *MakeComponent(uint type, GM_DesignStruct *design, GM_Component *parent)
    {
        for (G_FactoryItem *item = first; item; item = item->next)
            if (item->type == type)
                return item->Make(design, parent);
        return NULL;
    }
    // A copy of the component, from the factory of its class, NULL where no factory has it (the name is ours; inline,
    // g_menu.cpp)
    static GM_Component *MakeDup(GM_Component *component);

    // The last one registered, the start of the list
    static G_FactoryItem *first;
};

// What the factories register with (PS2's name): nothing reads it, Register being inline
extern G_GlobalFactory globalFactory;

// The factory of a component's class (PS2's), a global of the components' files: its constructor registers it with the
// class's type, which it takes from the class's GetType without an object
template <class T> class G_Factory : public G_FactoryItem
{
public:
    G_Factory()
    {
        type = ((T *)NULL)->T::GetType();
        G_FactoryItem::Make = Make;
        G_FactoryItem::MakeDup = MakeDup;
        globalFactory.Register(this);
    }

    static GM_Component *Make(GM_DesignStruct *design, GM_Component *parent)
    {
        return new T(design, parent);
    }
    static GM_Component *MakeDup(GM_Component *component)
    {
        return new T(component);
    }
};

// A menu (PS2 g_menu.cpp), 0x30 bytes. The PC's has twelve virtual functions, PS2's in its order without the
// destructor, Destroy and MartinovaKlavesa. The defaults are the base's vtable's: the empty ones are folded copies
// (0x409220, 0x409210, 0x605020), OnBeforeExchange and OnExchange call the menu's own OnBeforeCreate and OnCreate,
// and the copies of the inline ones are in the run of out-of-line accessors at 0x47a400, but OnKey's: the menus of that
// file override it, so LINK kept the copy of the first object that needs it, the file at 0x549140 (after 0x5493d0,
// which creates the menu of vtable 0x625234, the first vtable in .rdata to point to it). PS2's has the members in the
// same order, 4 bytes lower (its vtable is at the end).
// VTABLE: GAME 0x627834
class GM_Menu
{
public:
    GM_Menu();
    // Not virtual on the PC: Destroy and the loading screen's owner (0x6068aa) call it directly
    ~GM_Menu();

    // The menu's name
    virtual const char *OnBeforeCreate() = 0;
    virtual int OnCreate() { return 0; }
    virtual int OnClose() { return 0; }
    virtual const char *OnBeforeExchange() { return OnBeforeCreate(); }
    virtual int OnExchange() { return OnCreate(); }
    virtual int OnCreateChild(GM_Menu *child, uint) { return 0; }
    virtual int OnCloseChild(GM_Menu *child, uint, uint) { return 0; }
    // Escape closes the menu (1 is DIK_ESCAPE, from dinput.h through ijoy.h, which this header doesn't include: it moves
    // the game's files)
    // FUNCTION: GAME 0x5498f0
    virtual int OnKey(uchar key, uint)
    {
        if (key == 1)
            MenuClose(-1);
        return 0;
    }
    virtual int OnMouse(int x, int y, int z, uint, uint) { return 0; }
    virtual int OnClick(uint id) { return 0; }
    virtual int OnTick(uint time) { return 0; }
    virtual int OnChange(GM_Component *, GM_Component *) { return 0; }

    // The textures and sounds all menus share, which the first menu loads and the last one releases
    static void LoadResources();
    static void UnloadResources();
    // Creates the menu's components from its definition, activates the first one it can, calls OnCreate, plays the open
    // sound and tells the parent
    void Create();
    // The components of the definition, tables\menu\<name>.mnu
    void CreateCompsByDef(const char *name);
    // Deletes the menu with its components
    void Destroy();
    // Removes the component of that id, its children first, from its parent's children and the menu's components,
    // without deleting it (PS2's name and code)
    void DeleteComponent(uint id);
    // The components' ForceUpdate, each takes its value again (PC only, the name is ours: a key's binding, after the
    // menu that set it closed)
    void ForceUpdate();
    // Draws the menu's components (its parent's first, where MENUF_DRAW_PARENT is set) and, over the active menu,
    // the mouse's cursor
    void Draw(uint flags);
    // A frame of the menu: the mouse's movement and buttons (the buttons released, pressed and down, 4 bits each), the
    // key pressed or repeated, IGraph's shift keys and the frame's time. Closes a menu without components, ticks the
    // menu and its components, gives the key or the mouse's click to the active component and else moves the
    // activation (the arrows and Tab, or the mouse over a component), then clicks what was clicked; a closing menu is
    // destroyed at the end, its parent active again, or without one ends ExecuteMenu with -1. Returns OnClick's result.
    int Tick(int mouse_rx, int mouse_ry, int mouse_rz, uint buttons, uint key, uint shift_keys, uint time);
    // Opens a menu over the active one (PS2's name): the active menu becomes its parent, which gets the id back in
    // OnCreateChild and OnCloseChild, and the new one is created and active. Called on the menu, which it doesn't read.
    void MenuOpen(GM_Menu *menu, uint id);
    // Creates the menu's components again (PS2's name): deletes them, creates those of OnBeforeExchange's definition,
    // activates the component of the active one's id again (or the next one) and calls OnExchange and OnChange
    void MenuExchange();
    // Closes the menu with that code (PS2's name): tells the parent (OnCloseChild), then OnClose. Tick destroys it at
    // the frame's end. PS2's ends ExecuteMenu with -1 here where the menu has no parent, the PC's Tick does.
    void MenuClose(uint code);
    // Closes the menu with the code and its parents with -1, and ends ExecuteMenu with the result (PS2's name)
    void MenuCloseAll(uint code, uint result);
    // Centers the component of that id, if the menu has one, vertically in its parent, or on the screen without one
    // (PS2's name; PS2's UtilCenterH, horizontally, the PC doesn't have)
    void UtilCenterV(uint id);
    // Enables the component of that id, if the menu has one, with true (COMPF_ENABLED), and disables it with false:
    // PS2's name, and its code the same
    void SetDisabled(uint id, bool enabled);
    // Whether the component of that id is enabled (COMPF_ENABLED), false where the menu has none (PS2's name)
    bool GetDisabled(uint id);
    // Shows the component of that id, if the menu has one, with true (COMPF_VISIBLE), and hides it with false: PS2's
    // name, and its code the same
    void SetHidden(uint id, bool visible);
    // Sets or clears COMPF_ALTERNATE_STYLE and COMPF_ALTERNATE_COLOR of the component of that id, if the menu has one
    // (PS2's names and code)
    void SetAlternateStyle(uint id, bool style);
    void SetAlternateColor(uint id, bool color);
    // Sets the text, of the text database, of the component of that id, if the menu has one
    void SetTextID(uint id, uint text_id);
    // The text database's id of the text of the component of that id, 0 where the menu has none
    uint GetTextID(uint id);
    // Sets the text of the component of that id, if the menu has one
    void SetText(uint id, uchar *text);
    // Sets the string of the component of that id, if the menu has one
    void SetString(uint id, uchar *text);
    // The text of the component of that id, NULL where the menu has none
    uchar *GetText(uint id);
    // Sets the value of the component of that id, if the menu has one
    void SetFloat(uint id, float value);
    // The value of the component of that id, 0 where the menu has none
    float GetFloat(uint id);
    // Sets the dword of the component of that id, if the menu has one (a text edit's length)
    void SetDword(uint id, uint value);
    // The dword of the component of that id, 0 where the menu has none (a list's selection; PS2's name)
    uint GetDword(uint id);
    // Sets the bool of the component of that id, if the menu has one (a yes or no selection's)
    void SetBool(uint id, bool value);
    // The bool of the component of that id, false where the menu has none
    bool GetBool(uint id);
    // Sets the pointer of the component of that id, if the menu has one (a list's texts; PS2's name)
    void SetPointer(uint id, void *value);
    // The range of the component of that id, if the menu has one, left as it was otherwise (a view scroll's drag;
    // PS2's name)
    void GetRangeFloat(uint id, float &min, float &max);
    // Sets the range of the component of that id, if the menu has one (a selection's texts)
    void SetRangeDword(uint id, uint min, uint max);
    // Activates the component of that id, if it can be activated, and else none
    void ActivateByID(uint id);
    // Activates the component of that id, or else the next one that can be activated
    void ActivateByIDOrNext(uint id);
    // Activates the component of that id, or else the previous one that can be activated (PS2's name)
    void ActivateByIDOrPrev(uint id);
    // The menu's component of that id, NULL for none
    GM_Component *FindComponentByID(uint id);
    // Of the components that can be activated, the one with the highest id below id, or else the highest one
    GM_Component *FindComponentByIDPrev(uint id);
    // Of the components that can be activated, the one with the lowest id above id, or else the lowest one
    GM_Component *FindComponentByIDNext(uint id);
    // The component that can be activated before the one of that id in the menu's list, around from its end, NULL
    // where no other can (PC only, the name is ours: the left arrow's and Shift+Tab's)
    GM_Component *FindComponentPrev(uint id);
    // The one after it, around from the list's start (PC only, the name is ours: the right arrow's and Tab's)
    GM_Component *FindComponentNext(uint id);
    // Adds a copy of the component of that id, with the new id, at y in its parent, and makes room for it as
    // PridejComponentPod does (PS2's name, Czech for "add a component"). Returns where the copy ends, the next one's y;
    // y where there is no copy.
    float PridejComponent(float y, uint id, uint new_id, uint grow_id, uint move_id1, uint move_id2, uint move_id3);
    // Adds a copy of the component of that id, with the new id, right below it (PS2's name, Czech for "add a component
    // below"), and makes room for it: the component of grow_id (the window around) grows by its height, and those of
    // the other three ids (the items below) move down by it. An id of 0 is none.
    void PridejComponentPod(uint id, uint new_id, uint grow_id, uint move_id1, uint move_id2, uint move_id3);
    // Runs the menu until one of its functions sets the result (zz_globalReturnCode), then destroys it and returns the
    // result. While it runs it ticks the mission, or only the game's camera; the HUD's flags are pushed and the menus'
    // set. PS2's has a fourth bool, which both calls in its main pass as false; neither build reads the third.
    static uint ExecuteMenu(GM_Menu *menu, bool tick_mission, bool);
    // Where the menu's camera goes: an item's id moves it to the item's frame (_GM_MainMenuTargets), which TickCamera
    // then approaches; MENUCAM_START puts it at once at "camera_start" (or where the camera is), looking at a point 10
    // ahead, and MENUCAM_NONE takes the scene's camera as it is. Only an item's id leaves TickCamera running.
    static void SetCameraTargetID(uint id);
    static void TickCamera(uint time);

    GM_Menu *parent;                    // 0x4, PS2's Create calls its OnCreateChild
    // 0x8, what Draw draws, with its children: ExecuteMenu creates the menu while it is NULL (the name is ours)
    GM_Component *root;
    GM_Component *active;               // 0xc, the active component, which has COMPF_ACTIVE (the name is ours)
    std::vector<GM_Component *> components; // 0x10, PS2's Destroy deletes them
    // 0x20, set by MenuClose, for Tick (the name is ours); Create plays the open sound while it is false
    bool closing;
    int close_code;                     // 0x24, MenuClose's, 0 again once Tick destroyed the menu (the name is ours)
    // 0x28, MenuOpen's id, which the parent gets back in OnCreateChild and OnCloseChild (the name is ours)
    uint open_id;
    uint flags;                         // 0x2c, MENUF_*

    // The screen relative to 800x600: x of the HUD's screen with Matrox Parhelia's two or three screens (PS2's relative
    // to 640x480)
    static S_vector2 menuScreenScale;
    // The menu ExecuteMenu runs
    static GM_Menu *activeMenuWindow;
    // The mouse (PC only, the names are ours): Tick clamps its position to the screen and moves the cursor there while
    // the mouse is in use, from a move of more than 10 pixels from the cursor, a button or the wheel until a key moves
    // the activation
    static bool mouseInUse;
    static int cursorX, cursorY;
    static int mouseX, mouseY;
    // What ExecuteMenu returns: it runs the menu while this is 0
    static int zz_globalReturnCode;
    // Counts a second down for the blinking cursor
    static uint zz_blinkTime;
    // The menus that exist (PC only, the name is ours): the first one loads the resources, the last one releases them
    static int menuCount;
    // The resources (PS2's names). PS2 has no close sound and leaves it NULL; the PC loads it and adds the clip.
    static I3D_sound *menuSoundOpen;
    static I3D_sound *menuSoundClose;
    static I3D_sound *menuSoundChange;
    static ITexture *textureMenuTop;
    static ITexture *textureMenuBottom;
    static ITexture *textureSponka;     // PC only, the name is ours, after its file
    static ITexture *textureProgress;
    // PS2's memory card's and its wait's, which the PC doesn't load (or the two are PS2's _gm_precached and
    // _gm_precachedNumOf, which follow them there)
    static ITexture *textureMemory;
    static ITexture *textureWait;
    // The menu camera (PS2's names): the id SetCameraTargetID was given, 0 once the camera stands, the scene's camera,
    // where it is and looks now, where it goes and its speeds there, and TickCamera's circling
    static uint lastKameraTargetID;
    static I3D_camera *tc_frame;
    static S_vector tc_actCamera, tc_actTarget;
    static S_vector tc_destCamera, tc_destTarget;
    static S_vector tc_speedCamera, tc_speedTarget;
    static S_vector circlePos;
    static float circleTime;
};

// The base's inline functions the linker folded, by name after the copies our linker keeps (foldfix): OnBeforeExchange,
// OnExchange, OnCloseChild and OnMouse (with GM_Component::Mouse) in the run of out-of-line accessors at 0x47a400, as
// ours in C_program.cpp's object, and OnCreateChild's return of 0 (with GM_Component::Key and the menus' OnKey)
// SYNTHETIC: GAME 0x47a400
// ?OnBeforeExchange@GM_Menu@@UAEPBDXZ

// SYNTHETIC: GAME 0x47a410
// ?OnExchange@GM_Menu@@UAEHXZ

// SYNTHETIC: GAME 0x47a420
// ?OnCloseChild@GM_Menu@@UAEHPAV1@II@Z

// SYNTHETIC: GAME 0x47a430
// ?OnMouse@GM_Menu@@UAEHHHHII@Z

// SYNTHETIC: GAME 0x605020
// ?OnChange@GM_Menu@@UAEHPAVGM_Component@@0@Z

// The engine's S_vector operators (I3d_math.h), which TickCamera calls out of line: the original kept the copies of the
// files at 0x404ce0 (operator-) and 0x409390 (operator* and operator+), docs/game-files.md
// LIBRARY: GAME 0x407540
// ??GS_vector@@QBE?AU0@ABU0@@Z

// And Dot, which C_traffic_generator::TryGoToAssHole calls out of line, the copy after operator-'s
// LIBRARY: GAME 0x407570
// ?Dot@S_vector@@QBEMABU1@@Z

// LIBRARY: GAME 0x40add0
// ??DS_vector@@QBE?AU0@ABM@Z

// LIBRARY: GAME 0x40ae00
// ??HS_vector@@QBE?AU0@ABU0@@Z

// And Magnitude and Square, which C_game::Tick calls out of line: the original kept the copies of the files at
// 0x413d90 (Magnitude) and 0x44c520 (Square), docs/game-files.md
// LIBRARY: GAME 0x415ae0
// ?Magnitude@S_vector@@QBEMXZ

// LIBRARY: GAME 0x4564d0
// ?Magnitude2@S_vector@@QBEMXZ
