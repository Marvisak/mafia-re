#pragma once

#include "main.h"

#include <d3d8.h>

// From the DirectX SDK's dxguid.lib, the only one of its GUIDs setup uses
// GLOBAL: SETUP 0x40d37c
// GLOBAL: SETUP10 0x40c36c
// GLOBAL: SETUPCZ 0x40d37c
// GLOBAL: SETUPPL 0x40d37c
// GLOBAL: SETUPSTEAM 0x40414c
// IID_IDirectDraw7

// A resolution of the adapter and what LoadAdapterModes found for it; the resolution box's item data point here
struct S_adapter_mode
{
    uint width;
    uint height;
    uint flags;
};

// S_adapter_mode::flags: the bit depths the resolution comes in and the multisample types Direct3D accepts for it
// (the names are ours)
#define BIT_DEPTH_16 0x1
#define BIT_DEPTH_32 0x2
#define MULTISAMPLE_2X_WINDOWED 0x4
#define MULTISAMPLE_4X_WINDOWED 0x8
#define MULTISAMPLE_2X_FULLSCREEN 0x10
#define MULTISAMPLE_4X_FULLSCREEN 0x20
#define MULTISAMPLE_WINDOWED (MULTISAMPLE_2X_WINDOWED | MULTISAMPLE_4X_WINDOWED)
#define MULTISAMPLE_FULLSCREEN (MULTISAMPLE_2X_FULLSCREEN | MULTISAMPLE_4X_FULLSCREEN)
#define MULTISAMPLE_MASK (MULTISAMPLE_WINDOWED | MULTISAMPLE_FULLSCREEN)

// The most modes LoadAdapterModes keeps in adapter_modes
#define MAX_ADAPTER_MODES 256

int GetTotalVRAM(GUID *guid);
bool LoadAdapterRefreshRates();
bool LoadAdapterModes();
// LoadAdapterData's mode: an entry of the resolution box, or this for the settings' resolution (the name is ours)
#define MODE_FROM_SETTINGS (-1)
// Lists that resolution's bit depths and antialiasing levels
bool LoadAdapterData(int mode);
bool LoadD3D8();
void FreeD3D8();

// The Czech setup's dynamic initializers (hw.cpp's dialog_state and settings): built without optimization, each
// entry of the initializer table calls the constructor's code instead of jumping to it, so reccmp doesn't pair
// them through the table
// SYNTHETIC: SETUPCZ 0x402c70
// $E2

// SYNTHETIC: SETUPCZ 0x402c80
// $E1

// SYNTHETIC: SETUPCZ 0x402cf0
// $E5

// SYNTHETIC: SETUPCZ 0x402d00
// $E4
