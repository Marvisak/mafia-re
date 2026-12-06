// setup.exe has two source files (the Rich header has two objects from the compiler), whose names are unknown. 1.2
// has this one's code at 0x401000-0x4025b0, in the order of this file apart from Error, and hw.cpp's after it; 1.0
// at 0x401000-0x4021b0, in the same order.
// 1.0 has its texts in the code and the dialog: 1.2 moved them to a string table, set at WM_INITDIALOG.
// Steam's Czech setup (2002-08-23, between 1.0 and 1.2) was built without optimization (VC6 SP5 without the Processor
// Pack, /Od /Ob1 /Oi /Gf /Gy /G6), which keeps the source's shape: every local and an inlined function's non-constant
// arguments in stack slots of their own, every statement where it is written, the cases in source order. Its build
// (setup_czech) compiles this file and hw.cpp the same way, with what came later behind SETUP_DATE (the caption text,
// the W-buffer test, the multisampling order), and gives its code byte for byte. So the statements of both files have
// that build's shape, also where no comment says so (a result kept in a local, a test split in two, a continue for
// each test, an early return); a comment names it where the spelling is one nobody would choose.
// Without optimization VC6 lays out each scope's locals by a hash of their names (tools/bsshash.py's bucket mod 16,
// the lowest at the top of the frame), so the locals' names in both files, which are ours, are chosen to give the
// Czech setup's frames. The optimized builds don't depend on them.
#include "main.h"
#include "hw.h"
#include <settings_registry.h>
#include "res/resource.h"

#include <commctrl.h>

// This file's only global in 1.2, the start of its .data; the rest are in hw.cpp. The initializer is the binary's
// (it lives in .data, not .bss), though WinMain overwrites it.
// GLOBAL: SETUP 0x40e040
// GLOBAL: SETUP10 0x40d040
// GLOBAL: SETUPCZ 0x40e040
// GLOBAL: SETUPPL 0x40e040
// GLOBAL: SETUPSTEAM 0x405019
bool settings_loaded = true;

INT_PTR CALLBACK DialogFunc(HWND hWnd, UINT Msg, WPARAM wParam, LPARAM lParam);

// GetWindowHandles and GetCheck are inline: 1.2 has no out-of-line copy of them, which /OPT:NOREF would have kept.
// Steam's rebuild calls both, with these parameters; the names are ours.
// FUNCTION: SETUPSTEAM 0x401190
inline void GetWindowHandles(S_state &state, HWND main_window)
{
    state.windows.main = main_window;
    state.windows.display = GetDlgItem(main_window, IDC_COMBO_DISPLAY);
    state.windows.resolution = GetDlgItem(main_window, IDC_COMBO_RESOLUTION);
    state.windows.bit_depth = GetDlgItem(main_window, IDC_COMBO_BITDEPTH);
    state.windows.antialiasing = GetDlgItem(main_window, IDC_COMBO_ANTIALIASING);
    state.windows.driver_version = GetDlgItem(main_window, IDC_DRIVERVERSION);
    state.windows.vram_size = GetDlgItem(main_window, IDC_VRAMSIZE);
    state.windows.refresh_rate = GetDlgItem(main_window, IDC_COMBO_REFRESHRATE);
}

// static, which explains both builds' order: VC6 emits a static function after its first caller (1.2 has it after
// DialogFunc), VS2008's link-time code generation where it is defined. Not inline: VC6 inlines that into DialogFunc.
// FUNCTION: SETUPSTEAM 0x4011f0
static void Error(const char *msg)
{
#if SETUP_DATE < SETUP_DATE_CZECH
    // STRING: SETUP10 0x40d1e4
    MessageBoxA(dialog_state.windows.main, msg, "Setup error", MB_OK);
#else
    char buffer[128];
    if (LoadStringA(NULL, IDS_SETUPERROR, buffer, sizeof(buffer)) == 0)
    {
        // STRING: SETUP 0x40e138
        // STRING: SETUPCZ 0x40e138
        // STRING: SETUPPL 0x40e138
        strcpy(buffer, "Setup error");
    }
    MessageBoxA(dialog_state.windows.main, msg, buffer, MB_OK);
#endif
    EndDialog(dialog_state.windows.main, 0);
}

#if SETUP_DATE >= SETUP_DATE_CZECH
// FUNCTION: SETUP 0x401000
// FUNCTION: SETUPCZ 0x401000
// FUNCTION: SETUPPL 0x401000
// FUNCTION: SETUPSTEAM 0x401270
bool SetText(HWND window, uint uid)
{
    char buffer[1024];
    if (LoadStringA(NULL, uid, buffer, sizeof(buffer)))
    {
        SetWindowTextA(window, buffer);
        return true;
    }
    return false;
}

// Inlined into DialogFunc in Steam's rebuild
// FUNCTION: SETUP 0x401050
// FUNCTION: SETUPCZ 0x401050
// FUNCTION: SETUPPL 0x401050
bool SetDialogText(HWND main_window, int dlg, uint uid)
{
    char buffer[1024];
    if (LoadStringA(NULL, uid, buffer, sizeof(buffer)))
    {
        SetWindowTextA(GetDlgItem(main_window, dlg), buffer);
        return true;
    }
    return false;
}
#endif

// FUNCTION: SETUP 0x4010b0
// FUNCTION: SETUP10 0x401000
// FUNCTION: SETUPCZ 0x4010a0
// FUNCTION: SETUPPL 0x4010b0
// FUNCTION: SETUPSTEAM 0x4012e0
int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPSTR lpCmdLine, int nShowCmd)
{
    dialog_state.hinst = hInstance;
    InitCommonControls();
    settings_loaded = LoadSettings(settings);
    DialogBoxParamA(hInstance, MAKEINTRESOURCEA(IDD_MAIN), NULL, DialogFunc, 0);
    FreeD3D8();
    return 0;
}

// FUNCTION: SETUPSTEAM 0x401340
inline void GetCheck(int id, bool &value)
{
    // ? true : false is the Czech setup's: the optimized builds compile the bare compare alike
    value = SendDlgItemMessageA(dialog_state.windows.main, id, BM_GETCHECK, 0, 0) == BST_CHECKED ? true : false;
}

// Every call of these four is inlined, in every build; their names are ours. The Czech setup shows three of them
// through the stack slots of their calls (EnableItem's id, which the conversion to uint makes one, and its handle;
// SetCheck's flag; SetSelection's index). AddString's arguments are constants and an address, which leave no trace
// there; it is the simplest helper that fits Steam's .reloc (setup/CMakeLists.txt), not a certain one.
inline void EnableItem(uint id, BOOL enable)
{
    HWND window = GetDlgItem(dialog_state.windows.main, id);
    EnableWindow(window, enable);
}

inline void AddString(int id, const char *text)
{
    SendDlgItemMessageA(dialog_state.windows.main, id, CB_ADDSTRING, 0, (LPARAM)text);
}

inline void SetSelection(int id, int index)
{
    SendDlgItemMessageA(dialog_state.windows.main, id, CB_SETCURSEL, index, 0);
}

inline void SetCheck(int id, bool checked)
{
    SendDlgItemMessageA(dialog_state.windows.main, id, BM_SETCHECK, checked ? BST_CHECKED : BST_UNCHECKED, 0);
}

// FUNCTION: SETUP 0x401220
// FUNCTION: SETUP10 0x401170
// FUNCTION: SETUPCZ 0x401210
// FUNCTION: SETUPPL 0x401220
// FUNCTION: SETUPSTEAM 0x401370
void ToggleFields()
{
    if (settings.fullscreen)
    {
        EnableItem(IDC_CHECK_VSYNC, TRUE);
        EnableItem(IDC_COMBO_REFRESHRATE, TRUE);
        EnableItem(IDC_COMBO_BITDEPTH, TRUE);
    }
    else
    {
        EnableItem(IDC_CHECK_VSYNC, FALSE);
        EnableItem(IDC_COMBO_REFRESHRATE, FALSE);
        EnableItem(IDC_COMBO_BITDEPTH, FALSE);
    }

    if (!settings.disable_sound)
    {
        EnableItem(IDC_COMBO_SOUND, TRUE);
        EnableItem(IDC_CHECK_SOFTWAREMIXINGONLY, TRUE);
        EnableItem(IDC_CHECK_DISABLEEAX, TRUE);
    }
    else
    {
        EnableItem(IDC_COMBO_SOUND, FALSE);
        EnableItem(IDC_CHECK_SOFTWAREMIXINGONLY, FALSE);
        EnableItem(IDC_CHECK_DISABLEEAX, FALSE);
    }
}

// FUNCTION: SETUP 0x401320
// FUNCTION: SETUP10 0x401270
// FUNCTION: SETUPCZ 0x401410
// FUNCTION: SETUPPL 0x401320
// FUNCTION: SETUPSTEAM 0x401470
void ToggleExpertSettings()
{
    // A static of the only function that uses it: Steam's build places it after the settings, whose constructor
    // the compiler turned into initialized data, which a global's initializer would be placed before.
    // 1.0 and 1.2 read and write it as a dword, Steam's rebuild as a byte.
#ifdef SETUP_STEAM
    // GLOBAL: SETUPSTEAM 0x40505b
    static bool expert_settings_enabled = true;
#else
    // The Czech setup's (0x40e044) has no marker: built without optimization, VC6 leaves it out of the PDB, so
    // reccmp has no name for ours and compares the two addresses
    // GLOBAL: SETUP 0x40e044
    // GLOBAL: SETUP10 0x40d044
    // GLOBAL: SETUPPL 0x40e044
    static BOOL expert_settings_enabled = TRUE;
#endif
    RECT window_rect;
    GetWindowRect(dialog_state.windows.main, &window_rect);
    // A const local: the Czech setup stores it and folds every use
    const int expert_height = 75;

    // The button's handle goes through a local: 1.2 calls GetDlgItem before pushing the string id, which keeps
    // the two branches from sharing their tails
    if (expert_settings_enabled)
    {
        SetWindowPos(dialog_state.windows.main, HWND_TOP, window_rect.left, window_rect.top, window_rect.right - window_rect.left, window_rect.bottom - window_rect.top - expert_height, SWP_SHOWWINDOW);
        expert_settings_enabled = false;
        HWND button = GetDlgItem(dialog_state.windows.main, IDC_BUTTON_EXPERTSETTINGS);
#if SETUP_DATE < SETUP_DATE_CZECH
        // STRING: SETUP10 0x40d094
        SetWindowTextA(button, "Open expert settings...");
#else
        SetText(button, IDS_OPENEXPERTSETTINGS);
#endif
    }
    else
    {
        SetWindowPos(dialog_state.windows.main, HWND_TOP, window_rect.left, window_rect.top, window_rect.right - window_rect.left, window_rect.bottom - window_rect.top + expert_height, SWP_SHOWWINDOW);
        expert_settings_enabled = true;
        HWND button = GetDlgItem(dialog_state.windows.main, IDC_BUTTON_EXPERTSETTINGS);
#if SETUP_DATE < SETUP_DATE_CZECH
        // STRING: SETUP10 0x40d078
        SetWindowTextA(button, "Close expert settings...");
#else
        SetText(button, IDS_CLOSEEXPERTSETTINGS);
#endif
    }
}

// FUNCTION: SETUP 0x4013e0
// FUNCTION: SETUP10 0x401330
// FUNCTION: SETUPCZ 0x4014f0
// FUNCTION: SETUPPL 0x4013e0
// FUNCTION: SETUPSTEAM 0x401550
INT_PTR CALLBACK DialogFunc(HWND hWnd, UINT Msg, WPARAM wParam, LPARAM lParam)
{
    switch (Msg)
    {
    case WM_INITDIALOG:
    {
#if SETUP_DATE >= SETUP_DATE_CZECH
#if SETUP_DATE >= SETUP_DATE_POLISH
        SetText(hWnd, IDS_SETUP);
#endif
        SetDialogText(hWnd, IDC_BUTTON_AUTODETECT, IDS_AUTODETECT);
        SetDialogText(hWnd, IDC_BUTTON_EXIT, IDS_EXIT);
        SetDialogText(hWnd, IDC_BUTTON_SAVE, IDS_SAVE);
        SetDialogText(hWnd, IDC_CHECK_HARDWARETRANSFORM, IDS_HARDWARETRANSFORM);
        SetDialogText(hWnd, IDC_CHECK_SUSPENDWHENINACTIVE, IDS_SUSPENDWHENINACTIVE);
        SetDialogText(hWnd, IDC_CHECK_TRIPLEBUFFERING, IDS_TRIPLEBUFFERING);
        SetDialogText(hWnd, IDC_CHECK_VSYNC, IDS_VSYNC);
        SetDialogText(hWnd, IDC_CHECK_MULTIPASSRENDERING, IDS_MULTIPASSRENDERING);
        SetDialogText(hWnd, IDC_CHECK_CLIPALWAYS, IDS_CLIPALWAYS);
        SetDialogText(hWnd, IDC_CHECK_WBUFFER, IDS_WBUFFER);
        SetDialogText(hWnd, IDC_CHECK_TEXTURETRUECOLOR, IDS_TRUECOLOR);
        SetDialogText(hWnd, IDC_CHECK_TEXTURELOWDETAIL, IDS_LOWDETAIL);
        SetDialogText(hWnd, IDC_CHECK_TEXTURECOMPRESSED, IDS_COMPRESSED);
        SetDialogText(hWnd, IDC_CHECK_LIGHTMAPTRUECOLOR, IDS_TRUECOLOR);
        SetDialogText(hWnd, IDC_CHECK_SOFTWAREMIXINGONLY, IDS_SOFTWAREMIXINGONLY);
        SetDialogText(hWnd, IDC_CHECK_DISABLEEAX, IDS_DISABLEEAX);
        SetDialogText(hWnd, IDC_DISPLAY, IDS_DISPLAY);
        SetDialogText(hWnd, IDC_RESOLUTION, IDS_RESOLUTION);
        SetDialogText(hWnd, IDC_ANTIALIASING, IDS_ANTIALIASING);
        SetDialogText(hWnd, IDC_EXPERTSETTINGS, IDS_EXPERTSETTINGS);
        SetDialogText(hWnd, IDC_FULLSCREEN, IDS_FULLSCREEN);
        SetDialogText(hWnd, IDC_REFRESHRATE, IDS_REFRESHRATE);
        SetDialogText(hWnd, IDC_BITDEPTH, IDS_BITDEPTH);
        SetDialogText(hWnd, IDC_TEXTUREQUALITY, IDS_TEXTUREQUALITY);
        SetDialogText(hWnd, IDC_LIGHTMAPQUALITY, IDS_LIGHTMAPQUALITY);
        SetDialogText(hWnd, IDC_SOUND, IDS_SOUND);
#endif

        GetWindowHandles(dialog_state, hWnd);
        ToggleExpertSettings();

        if (!settings_loaded)
        {
            dialog_state.vram_size = GetTotalVRAM(NULL);
            goto autodetect;
        }
        // The autodetection comes back here (below, in IDC_BUTTON_AUTODETECT)
    autodetect_done:
        if (!LoadD3D8())
        {
#if SETUP_DATE < SETUP_DATE_CZECH
            // The message 1.2's string table has as IDS_DIRECTXENUMERROR, which its code doesn't load
            // STRING: SETUP10 0x40d11c
            Error("DirectX : Display devices could not be enumerated.");
#else
            char buffer[256];
            if (LoadStringA(NULL, IDS_SETUPERROR, buffer, sizeof(buffer)) == 0)
            {
                // The original's slip: IDS_SETUPERROR is the caption's text (Error loads it again), where this
                // fallback and 1.0 have the message, IDS_DIRECTXENUMERROR's
                // STRING: SETUP 0x40e0e8
                // STRING: SETUPCZ 0x40e104
                // STRING: SETUPPL 0x40e0e8
                strcpy(buffer, "DirectX : Display devices could not be enumerated.");
            }
            Error(buffer);
#endif
        }
        // The controls are refreshed from here on, for WM_INITDIALOG and for the command cases that jump back. Steam's
        // build has this block's strings before those cases' (VS2008 keeps string literals in order of first use).
    refresh:
        SetCheck(IDC_CHECK_FULLSCREEN, settings.fullscreen);
        SetCheck(IDC_CHECK_TRIPLEBUFFERING, settings.triple_buffering);
        SetCheck(IDC_CHECK_HARDWARETRANSFORM, settings.hardware_transform);
        if (settings.hardware_transform)
        {
            settings.multipass_rendering = false;
        }
        SetCheck(IDC_CHECK_TEXTURETRUECOLOR, settings.texture_true_color);
        SetCheck(IDC_CHECK_TEXTURELOWDETAIL, settings.texture_low_detail);
        SetCheck(IDC_CHECK_VSYNC, settings.vsync);
        SetCheck(IDC_CHECK_LIGHTMAPTRUECOLOR, settings.lightmap_true_color);
        SetCheck(IDC_CHECK_TEXTURECOMPRESSED, settings.texture_compressed);
        SetCheck(IDC_CHECK_SOUND, settings.disable_sound ? false : true);
        SetCheck(IDC_CHECK_SOFTWAREMIXINGONLY, settings.software_mixing_only);
        SetCheck(IDC_CHECK_DISABLEEAX, settings.disable_eax);
        SetCheck(IDC_CHECK_SUSPENDWHENINACTIVE, settings.suspend_when_inactive);
        SetCheck(IDC_CHECK_CLIPALWAYS, settings.clip_always);
        SetCheck(IDC_CHECK_MULTIPASSRENDERING, settings.multipass_rendering);
#if SETUP_DATE >= SETUP_DATE_1_2
        if (!supports_w_buffer)
        {
            settings.w_buffer = false;
        }
#endif
        SetCheck(IDC_CHECK_WBUFFER, settings.w_buffer);
#if SETUP_DATE >= SETUP_DATE_1_2
        EnableWindow(GetDlgItem(hWnd, IDC_CHECK_WBUFFER), supports_w_buffer);
#endif

        SendDlgItemMessageA(dialog_state.windows.main, IDC_COMBO_SOUND, CB_RESETCONTENT, 0, 0);
#if SETUP_DATE < SETUP_DATE_CZECH
        // STRING: SETUP10 0x40d108
        AddString(IDC_COMBO_SOUND, "Stereo headphones");
        // STRING: SETUP10 0x40d0f8
        AddString(IDC_COMBO_SOUND, "Stereo speakers");
        // STRING: SETUP10 0x40d0e0
        AddString(IDC_COMBO_SOUND, "Quadraphonic speakers");
        // STRING: SETUP10 0x40d0c4
        AddString(IDC_COMBO_SOUND, "5.1 surround sound speakers");
        SetSelection(IDC_COMBO_SOUND, settings.sound_type);
#else
        char buffer[256];
        if (LoadStringA(NULL, IDS_STEREOHEADPHONES, buffer, sizeof(buffer)) == 0)
        {
            // STRING: SETUP 0x40e0d4
            // STRING: SETUPCZ 0x40e0f0
            // STRING: SETUPPL 0x40e0d4
            strcpy(buffer, "Stereo headphones");
        }
        AddString(IDC_COMBO_SOUND, buffer);

        if (LoadStringA(NULL, IDS_STEREOSPEAKERS, buffer, sizeof(buffer)) == 0)
        {
            // STRING: SETUP 0x40e0c4
            // STRING: SETUPCZ 0x40e0e0
            // STRING: SETUPPL 0x40e0c4
            strcpy(buffer, "Stereo speakers");
        }
        AddString(IDC_COMBO_SOUND, buffer);

        if (LoadStringA(NULL, IDS_QUADROPHONICSPEAKERS, buffer, sizeof(buffer)) == 0)
        {
            // STRING: SETUP 0x40e0ac
            // STRING: SETUPCZ 0x40e0c8
            // STRING: SETUPPL 0x40e0ac
            // STRING: SETUPSTEAM 0x4041f8
            strcpy(buffer, "Quadraphonic speakers");
        }
        AddString(IDC_COMBO_SOUND, buffer);

        if (LoadStringA(NULL, IDS_SURROUNDSPEAKERS, buffer, sizeof(buffer)) == 0)
        {
            // STRING: SETUP 0x40e090
            // STRING: SETUPCZ 0x40e0ac
            // STRING: SETUPPL 0x40e090
            strcpy(buffer, "5.1 surround sound speakers");
        }
        AddString(IDC_COMBO_SOUND, buffer);
        SetSelection(IDC_COMBO_SOUND, settings.sound_type);
#endif
        LoadAdapterData(MODE_FROM_SETTINGS);
        ToggleFields();

        // GetDlgItem for every message, as every build calls it
        SendMessageA(GetDlgItem(hWnd, IDC_COMBO_LANGUAGE), CB_RESETCONTENT, 0, 0);
        // STRING: SETUP 0x40e088
        // STRING: SETUP10 0x40d0bc
        // STRING: SETUPCZ 0x40e0a4
        // STRING: SETUPPL 0x40e088
        int item = SendMessageA(GetDlgItem(hWnd, IDC_COMBO_LANGUAGE), CB_ADDSTRING, 0, (LPARAM)"English");
        SendMessageA(GetDlgItem(hWnd, IDC_COMBO_LANGUAGE), CB_SETITEMDATA, item, LANGUAGE_ENGLISH);
        // The typo is the original's
        // STRING: SETUP 0x40e080
        // STRING: SETUP10 0x40d0b4
        // STRING: SETUPCZ 0x40e09c
        // STRING: SETUPPL 0x40e080
        item = SendMessageA(GetDlgItem(hWnd, IDC_COMBO_LANGUAGE), CB_ADDSTRING, 0, (LPARAM)"Deutch");
        SendMessageA(GetDlgItem(hWnd, IDC_COMBO_LANGUAGE), CB_SETITEMDATA, item, LANGUAGE_GERMAN);
        // STRING: SETUP 0x40e078
        // STRING: SETUP10 0x40d0ac
        // STRING: SETUPCZ 0x40e094
        // STRING: SETUPPL 0x40e078
        item = SendMessageA(GetDlgItem(hWnd, IDC_COMBO_LANGUAGE), CB_ADDSTRING, 0, (LPARAM)"Cesky");
        SendMessageA(GetDlgItem(hWnd, IDC_COMBO_LANGUAGE), CB_SETITEMDATA, item, LANGUAGE_CZECH);

        int language_count = SendMessageA(GetDlgItem(hWnd, IDC_COMBO_LANGUAGE), CB_GETCOUNT, 0, 0);
        for (int i = 0; i < language_count; i++)
        {
            // The item data in item, as the Czech setup has it
            item = SendMessageA(GetDlgItem(hWnd, IDC_COMBO_LANGUAGE), CB_GETITEMDATA, i, 0);
            if (item == settings.language)
            {
                SendMessageA(GetDlgItem(hWnd, IDC_COMBO_LANGUAGE), CB_SETCURSEL, i, 0);
                break;
            }
        }
        break;
    }
    case WM_COMMAND:
        // The cases in the Czech setup's order; all but the exit prompt's "No" break to the return at the end, as
        // there. Steam's build agrees where it shows the order: the checkbox case's "Warning" comes before the exit
        // prompt's strings.
        switch (LOWORD(wParam))
        {
        case IDC_CHECK_FULLSCREEN:
        case IDC_CHECK_TRIPLEBUFFERING:
        case IDC_CHECK_SOUND:
        case IDC_CHECK_TEXTURELOWDETAIL:
        case IDC_CHECK_VSYNC:
        case IDC_CHECK_TEXTURETRUECOLOR:
        case IDC_CHECK_LIGHTMAPTRUECOLOR:
        case IDC_CHECK_TEXTURECOMPRESSED:
        case IDC_CHECK_SUSPENDWHENINACTIVE:
        case IDC_CHECK_HARDWARETRANSFORM:
        case IDC_CHECK_DISABLEEAX:
        case IDC_CHECK_SOFTWAREMIXINGONLY:
        case IDC_CHECK_CLIPALWAYS:
        case IDC_CHECK_MULTIPASSRENDERING:
        case IDC_CHECK_WBUFFER:
            // Whichever box was clicked, all of them are read
            GetCheck(IDC_CHECK_FULLSCREEN, settings.fullscreen);
            GetCheck(IDC_CHECK_TRIPLEBUFFERING, settings.triple_buffering);
            GetCheck(IDC_CHECK_HARDWARETRANSFORM, settings.hardware_transform);
            GetCheck(IDC_CHECK_TEXTURETRUECOLOR, settings.texture_true_color);
            GetCheck(IDC_CHECK_TEXTURELOWDETAIL, settings.texture_low_detail);
            GetCheck(IDC_CHECK_VSYNC, settings.vsync);
            GetCheck(IDC_CHECK_LIGHTMAPTRUECOLOR, settings.lightmap_true_color);
            GetCheck(IDC_CHECK_TEXTURECOMPRESSED, settings.texture_compressed);
            GetCheck(IDC_CHECK_SOUND, settings.disable_sound);
            // The box turns the sound on, the setting turns it off. A conditional of two assignments is the Czech
            // setup's: an if/else of them compiles alike only with optimization, and x = !x in no build
            settings.disable_sound == true ? settings.disable_sound = false : settings.disable_sound = true;
            GetCheck(IDC_CHECK_SOFTWAREMIXINGONLY, settings.software_mixing_only);
            GetCheck(IDC_CHECK_DISABLEEAX, settings.disable_eax);
            GetCheck(IDC_CHECK_SUSPENDWHENINACTIVE, settings.suspend_when_inactive);
            GetCheck(IDC_CHECK_CLIPALWAYS, settings.clip_always);
            GetCheck(IDC_CHECK_MULTIPASSRENDERING, settings.multipass_rendering);
            GetCheck(IDC_CHECK_WBUFFER, settings.w_buffer);
            ToggleFields();
            if (settings.texture_true_color && LOWORD(wParam) == IDC_CHECK_TEXTURETRUECOLOR && dialog_state.vram_size < 64)
            {
#if SETUP_DATE < SETUP_DATE_CZECH
                int button = MessageBoxA(
                        hWnd,
                        // STRING: SETUP10 0x40d150
                        "Selecting truecolor textures is only recommended\n\rfor video cards with 64MB video RAM or above.\n\rContinue?",
                        // STRING: SETUP10 0x40d1bc
                        "Warning",
                        MB_YESNO | MB_ICONEXCLAMATION);
#else
                char buffer[256];
                if (LoadStringA(NULL, IDS_LOWVRAMWARNING, buffer, sizeof(buffer)) == 0)
                {
                    // The original's slip: the enumeration error's text for the fallback, not the warning's
                    strcpy(buffer, "DirectX : Display devices could not be enumerated.");
                }
                char title[128];
                if (LoadStringA(NULL, IDS_WARNING, title, sizeof(title)) == 0)
                {
                    // STRING: SETUP 0x40e11c
                    // STRING: SETUPCZ 0x40e08c
                    // STRING: SETUPPL 0x40e11c
                    strcpy(title, "Warning");
                }

                int button = MessageBoxA(hWnd, buffer, title, MB_YESNO | MB_ICONEXCLAMATION);
#endif
                // The button in a local, where the exit prompt compares the call: the Czech setup has both
                if (button == IDNO)
                {
                    settings.texture_true_color = false;
                    goto refresh;
                }
            }

            if (settings.hardware_transform && LOWORD(wParam) != IDC_CHECK_MULTIPASSRENDERING)
            {
                settings.multipass_rendering = false;
                goto refresh;
            }
            if (settings.multipass_rendering)
            {
                settings.hardware_transform = false;
                goto refresh;
            }
            break;
        case IDC_COMBO_SOUND:
            if (HIWORD(wParam) == CBN_SELCHANGE)
            {
                settings.sound_type = SendDlgItemMessageA(dialog_state.windows.main, IDC_COMBO_SOUND, CB_GETCURSEL, 0, 0);
                ToggleFields();
            }
            break;
        case IDC_COMBO_DISPLAY:
            if (HIWORD(wParam) == CBN_SELCHANGE)
            {
                // The selection is cut to a byte, into an int: every build extends it once, where a uchar local is
                // extended at its use
                int pos = (uchar)SendMessageA(dialog_state.windows.display, CB_GETCURSEL, 0, 0);
                settings.adapter = SendMessageA(dialog_state.windows.display, CB_GETITEMDATA, pos, 0);
                LoadAdapterModes();
            }
            break;
        case IDC_COMBO_RESOLUTION:
            if (HIWORD(wParam) == CBN_SELCHANGE)
            {
                int pos = SendMessageA(dialog_state.windows.resolution, CB_GETCURSEL, 0, 0);
                // Two tests and a cast into a second local, as the Czech setup has them
                LRESULT data = SendMessageA(dialog_state.windows.resolution, CB_GETITEMDATA, pos, 0);
                if (!data)
                {
                    break;
                }
                if (data == CB_ERR)
                {
                    break;
                }
                S_adapter_mode *selected_mode = (S_adapter_mode *)data;
                settings.width = selected_mode->width;
                settings.height = selected_mode->height;
                LoadAdapterRefreshRates();
                LoadAdapterData(pos);
            }
            break;
        case IDC_COMBO_ANTIALIASING:
            if (HIWORD(wParam) == CBN_SELCHANGE)
            {
                int pos = (uchar)SendMessageA(dialog_state.windows.antialiasing, CB_GETCURSEL, 0, 0);
                settings.antialiasing = SendMessageA(dialog_state.windows.antialiasing, CB_GETITEMDATA, pos, 0);
            }
            break;
        case IDC_COMBO_REFRESHRATE:
            if (HIWORD(wParam) == CBN_SELCHANGE)
            {
                int pos = (uchar)SendMessageA(dialog_state.windows.refresh_rate, CB_GETCURSEL, 0, 0);
                // The rate is cut to a byte too, as the original does
                settings.refresh_rate = (uchar)SendMessageA(dialog_state.windows.refresh_rate, CB_GETITEMDATA, pos, 0);
            }
            break;
        case IDC_COMBO_BITDEPTH:
            if (HIWORD(wParam) == CBN_SELCHANGE)
            {
                int pos = (uchar)SendMessageA(dialog_state.windows.bit_depth, CB_GETCURSEL, 0, 0);
                settings.bit_depth = SendMessageA(dialog_state.windows.bit_depth, CB_GETITEMDATA, pos, 0);
            }
            break;
        case IDC_BUTTON_EXPERTSETTINGS:
            ToggleExpertSettings();
            break;
        case IDC_COMBO_LANGUAGE:
        {
            int pos = SendMessageA(GetDlgItem(hWnd, IDC_COMBO_LANGUAGE), CB_GETCURSEL, 0, 0);
            if (pos != CB_ERR)
            {
                settings.language = SendMessageA(GetDlgItem(hWnd, IDC_COMBO_LANGUAGE), CB_GETITEMDATA, pos, 0);
            }
            break;
        }
        case IDC_BUTTON_AUTODETECT:
            // The autodetection is written once, here: WM_INITDIALOG jumps in, and every branch jumps back there. The
            // Czech setup has it in this case, reached through the stub VC6 makes for a goto into a switch, and the
            // optimized builds show the join (WM_INITDIALOG sets the constant register, mov edx, 0x20, and jumps past
            // this case's load of vram_size). Each branch sets all seven settings and ends in a goto of its own, as
            // in the Czech setup. The thresholds are megabytes of video memory.
        autodetect:
            settings.multipass_rendering = false;
            settings.suspend_when_inactive = true;
            settings.clip_always = false;
            settings.antialiasing = D3DMULTISAMPLE_NONE;
            settings.fullscreen = true;
            settings.hardware_transform = true;
            settings.vsync = false;
            settings.refresh_rate = D3DPRESENT_RATE_DEFAULT;
            settings.disable_sound = false;
            settings.software_mixing_only = false;
            if (dialog_state.vram_size <= 8)
            {
                settings.width = 640;
                settings.height = 480;
                settings.bit_depth = 16;
                settings.lightmap_true_color = false;
                settings.texture_true_color = false;
                settings.texture_low_detail = true;
                settings.texture_compressed = true;
                goto autodetect_done;
            }
            else if (dialog_state.vram_size <= 16)
            {
                settings.width = 800;
                settings.height = 600;
                settings.bit_depth = 16;
                settings.lightmap_true_color = true;
                settings.texture_true_color = false;
                settings.texture_low_detail = true;
                settings.texture_compressed = true;
                goto autodetect_done;
            }
            else if (dialog_state.vram_size <= 32)
            {
                settings.width = 800;
                settings.height = 600;
                settings.bit_depth = 32;
                settings.lightmap_true_color = true;
                settings.texture_true_color = false;
                settings.texture_low_detail = false;
                settings.texture_compressed = true;
                goto autodetect_done;
            }
            else if (dialog_state.vram_size <= 64)
            {
                settings.width = 1024;
                settings.height = 768;
                settings.bit_depth = 32;
                settings.lightmap_true_color = true;
                settings.texture_true_color = false;
                settings.texture_low_detail = false;
                settings.texture_compressed = true;
                goto autodetect_done;
            }
            else
            {
                settings.width = 1280;
                settings.height = 1024;
                settings.bit_depth = 32;
                settings.lightmap_true_color = true;
                settings.texture_true_color = true;
                settings.texture_low_detail = false;
                settings.texture_compressed = false;
                goto autodetect_done;
            }
        case IDC_BUTTON_SAVE:
            SaveSettings(settings);
            EndDialog(hWnd, 0);
            break;
        case IDC_BUTTON_EXIT:
            // No braces around this case: with them the Czech setup's frame comes out different
            S_settings saved_settings;
            LoadSettings(saved_settings);

            if (memcmp(&saved_settings, &settings, sizeof(S_settings)) != 0)
            {
#if SETUP_DATE < SETUP_DATE_CZECH
                // 1.2 has "Warning" as the title here too
                if (MessageBoxA(
                        hWnd,
                        // STRING: SETUP10 0x40d1c4
                        "Discard changes ?!",
                        // STRING: SETUP10 0x40d1d8
                        "WARNING...",
                        MB_YESNO | MB_ICONEXCLAMATION) == IDNO)
#else
                char buffer[256];
                if (LoadStringA(NULL, IDS_DISCARDCHANGES, buffer, sizeof(buffer)) == 0)
                {
                    // STRING: SETUP 0x40e124
                    // STRING: SETUPCZ 0x40e078
                    // STRING: SETUPPL 0x40e124
                    strcpy(buffer, "Discard changes ?!");
                }

                char title[128];
                if (LoadStringA(NULL, IDS_WARNING, title, sizeof(title)) == 0)
                {
                    strcpy(title, "Warning");
                }
                if (MessageBoxA(hWnd, buffer, title, MB_YESNO | MB_ICONEXCLAMATION) == IDNO)
#endif
                {
                    return 0;
                }
            }

            EndDialog(hWnd, -1);
            break;
        }
        break;
    }
    return 0;
}
