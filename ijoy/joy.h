#pragma once

#include "ijoy.h"

// The implementation of the interfaces in ijoy.h. Every name here is a guess: the classes' follow the Insanity
// engine's libraries, which call an interface's implementation <interface>_imp. Only the names of uninitialized data
// show in the bytes, through VC6's .bss order (SetCondition's conditions).

// From the DirectX 8.1 SDK: dinput.lib's data format and dxguid.lib's GUIDs. The axis GUIDs are only referenced by
// the data format's objects.
// GLOBAL: IJOY 0x1000d33c
// c_dfDIJoystick2
// GLOBAL: IJOY 0x1000d354
// GUID_Friction
// GLOBAL: IJOY 0x1000d364
// GUID_Inertia
// GLOBAL: IJOY 0x1000d374
// GUID_Damper
// GLOBAL: IJOY 0x1000d384
// GUID_Spring
// GLOBAL: IJOY 0x1000d394
// GUID_SawtoothDown
// GLOBAL: IJOY 0x1000d3a4
// GUID_SawtoothUp
// GLOBAL: IJOY 0x1000d3b4
// GUID_Triangle
// GLOBAL: IJOY 0x1000d3c4
// GUID_Sine
// GLOBAL: IJOY 0x1000d3d4
// GUID_Square
// GLOBAL: IJOY 0x1000d3e4
// GUID_RampForce
// GLOBAL: IJOY 0x1000d3f4
// GUID_ConstantForce
// GLOBAL: IJOY 0x1000d404
// GUID_POV
// GLOBAL: IJOY 0x1000d414
// GUID_Button
// GLOBAL: IJOY 0x1000d424
// GUID_Slider
// GLOBAL: IJOY 0x1000d434
// GUID_RzAxis
// GLOBAL: IJOY 0x1000d444
// GUID_RyAxis
// GLOBAL: IJOY 0x1000d454
// GUID_RxAxis
// GLOBAL: IJOY 0x1000d464
// GUID_ZAxis
// GLOBAL: IJOY 0x1000d474
// GUID_YAxis
// GLOBAL: IJOY 0x1000d484
// GUID_XAxis
// GLOBAL: IJOY 0x1000d494
// IID_IDirectInputDevice7A
// GLOBAL: IJOY 0x1000d4a4
// IID_IDirectInput7A

// An object (axis, button, POV...) of a device, from EnumObjects
struct S_object {
    DIDEVICEOBJECTINSTANCEA *instance;
    uint unknown_4;                 // 0 from EnumObjectsCallback, nothing reads them
    uint unknown_8;
    S_object *next;

    S_object()
    {
        memset(this, 0, sizeof(S_object));
    }
};

// An attached joystick, from EnumDevices
struct S_device {
    DIDEVICEINSTANCEA *instance;
    IDirectInputDevice7A *device;   // only while the objects are enumerated
    DIDEVCAPS caps;
    S_object *objects;
    S_device *next;
    bool ok;                        // set by EnumObjectsCallback; EnumDevices tests the context's instead
};

// What EnumDevices passes to its callback
struct S_enum_context {
    IDirectInput7A *direct_input;
    HWND hwnd;
    S_device *devices;
    bool ok;
};

class C_Joy_imp;
class C_FF_effect_imp;

// The joysticks a JoyBase created, one per device
struct S_joy_node {
    int device;
    C_Joy_imp *joy;
    S_joy_node *next;
};

// VTABLE: IJOY 0x1000d100
class C_JoyBase_imp : public C_JoyBase {
    uint ref;
    S_enum_context enum_context;
    HINSTANCE hinstance;
    IDirectInput7A *direct_input;
    HWND hwnd;
    int num_devices;
    S_joy_node *joys;

    void Close();
    bool EnumDevices();

public:
    C_JoyBase_imp(HINSTANCE hinstance, HWND hwnd, IDirectInput7A *direct_input, bool *ok);
    ~C_JoyBase_imp();
    void RemoveJoy(C_Joy_imp *joy);

    uint AddRef();
    uint Release();
    const char *GetAxisName(int device, int axis);
    bool GetAxisInfo(int device, int axis, S_joy_axis_info *info);
    const char *GetButtonName(int device, int button);
    int GetDeviceCount();
    IDirectInput7A *GetDirectInput();
    bool GetInfoStruct(S_joy_info *info, int device);
    const char *GetPOVName(int device, int pov);
    bool RunControlPanel();
    bool CreateJoy(C_Joy **joy, int device, uint flags);
};

// SYNTHETIC: IJOY 0x10001130
// C_JoyBase_imp::`scalar deleting destructor'

// SYNTHETIC: IJOY 0x10001780
// C_JoyBase::`scalar deleting destructor'

// A DirectInput effect type, from EnumEffects
struct S_effect_info {
    DIEFFECTINFOA info;
    bool supported;
};

// VTABLE: IJOY 0x1000d134
class C_Joy_imp : public C_Joy {
    uint ref;
    C_JoyBase_imp *joy_base;
    S_device *device_info;
    S_enum_context *enum_context;
    IDirectInput7A *direct_input;
    IDirectInputDevice7A *device;
    HWND hwnd;
    DIJOYSTATE2 device_state;
    S_joy_state state;
    S_joy_state last_state;         // before JOY_AXIS_RELATIVE
    bool acquired;
    bool force_feedback;
    S_effect_info effects[FF_NUM_TYPES];
    int num_effects;
    uint buttons_changed[JOY_NUM_BUTTONS / 32];
    bool pov_changed[JOY_NUM_POVS];
    float dead_zone[JOY_NUM_AXES];
    float saturation[JOY_NUM_AXES];
    uint axis_mode[JOY_NUM_AXES];   // JOY_AXIS_*
    float unknown_eec[JOY_NUM_AXES]; // 0 from the constructor, nothing reads it
    float half_range[JOY_NUM_AXES]; // half the device's range of an axis that can't be set to +-AXIS_RANGE
    float range_offset[JOY_NUM_AXES];

    bool Acquire(bool acquire);

public:
    C_Joy_imp(C_JoyBase_imp *base, S_device *info, S_enum_context *context, uint flags, bool *ok);
    ~C_Joy_imp();

    uint AddRef();
    uint Release();
    float GetDeadZone(int axis);
    bool SetDeadZone(int axis, float dead_zone);
    float GetDIDeadZone(int axis);
    bool SetDIDeadZone(int axis, float dead_zone);
    float GetSaturation(int axis);
    bool SetSaturation(int axis, float saturation);
    float GetDISaturation(int axis);
    bool SetDISaturation(int axis, float saturation);
    uint GetAxisMode(int axis);
    bool SetAxisMode(int axis, uint mode);
    float GetAxisState(int axis);
    bool IsButtonDown(int button);
    bool IsButtonPressed(int button);
    uint GetButtonsState(int group);
    uint GetButtonsPressed(int group);
    bool GetPOVState(float *angle, int pov);
    bool GetPOVChanged(float *angle, int pov);
    bool GetState(S_joy_state *state);
    bool GetStateChanges(S_joy_state *state);
    bool Update(uint flags);
    const char *GetAxisName(int axis);
    bool GetAxisInfo(int axis, S_joy_axis_info *info);
    const char *GetButtonName(int button);
    bool GetInfoStruct(S_joy_info *info);
    const char *GetPOVName(int pov);
    bool RunControlPanel();
    bool SetAutoCenter(bool on);
    float GetGain();
    bool SetGain(float gain);
    bool GetFFState(uint *state);
    bool SendFFCommand(int command);
    bool CreateEffect(C_FF_effect **effect);
};

// SYNTHETIC: IJOY 0x100023b0
// C_Joy::`scalar deleting destructor'

// SYNTHETIC: IJOY 0x100023d0
// C_Joy_imp::`scalar deleting destructor'

// An effect of a .ffe file
struct S_file_effect {
    IDirectInputEffect *effect;
    S_file_effect *next;
};

// What EnumEffectsInFile passes to its callback
struct S_file_context {
    S_file_effect *effects;
    IDirectInputDevice7A *device;
    int num_effects;
};

// VTABLE: IJOY 0x1000d278
class C_FF_effect_imp : public C_FF_effect {
    uint ref;
    C_Joy_imp *joy;
    int type;                       // FF_*
    IDirectInputDevice7A *device;
    IDirectInputEffect *effect;
    S_file_effect *file_effects;
    int num_effects;
    S_effect_info *effect_info;     // C_Joy_imp::effects
    int num_effect_info;
    DIEFFECT parameters;
    DIENVELOPE envelope;
    DICONSTANTFORCE constant_force;
    DIRAMPFORCE ramp_force;
    DIPERIODIC periodic;
    DICONDITION condition[2];
    uint axes[JOY_NUM_AXES];        // set by SetAxes, for the next SetEffect
    DWORD effect_axes[JOY_NUM_AXES]; // parameters.rgdwAxes
    uint num_axes;
    uint num_effect_axes;
    LONG direction[JOY_NUM_AXES];

    // Inline: SetEffect's [offset + pointer] address shows it, written out it gives [pointer + offset]
    bool IsSupported(int type) { return effect_info[type].supported; }

public:
    C_FF_effect_imp(C_Joy_imp *owner, IDirectInputDevice7A *input_device, S_effect_info *info, int num_info, bool *ok);
    ~C_FF_effect_imp();

    uint AddRef();
    uint Release();
    bool Play(uint iterations, bool solo);
    bool Stop(bool unload);
    bool SetEffect(int type, float direction, uint duration, float gain, const char *file_name, const void *data);
    bool SetAxes(int num_axes, const uchar *axes);
    bool SetGain(float gain, bool update);
    bool UpdateGain();
    bool SetDirection(float direction, bool update);
    bool UpdateDirection();
    bool SetDuration(uint duration, bool update);
    bool UpdateDuration();
    bool SetEnvelope(float attack_level, uint attack_time, float fade_level, uint fade_time, bool update);
    bool UpdateEnvelope();
    bool SetConstantForce(float magnitude, bool update);
    bool SetRampForce(float start, float end, bool update);
    bool SetPeriodic(float magnitude, float offset, float invert, uint period, bool update);
    bool SetCondition(const S_condition *condition_0, const S_condition *condition_1, bool update);
    bool UpdateEffect();
    bool GetEffectCaps(S_joy_effect_caps *caps, int type);
    int GetType();
    bool GetStatus(uint *status);
};

// SYNTHETIC: IJOY 0x100045b0
// C_FF_effect::`scalar deleting destructor'

// SYNTHETIC: IJOY 0x100045d0
// C_FF_effect_imp::`scalar deleting destructor'

// SetCondition's static conditions. This compiler puts a function's static into the PDB as a module-level symbol
// with its plain name, where reccmp doesn't look for one, so a by-name marker matches it.
// GLOBAL: IJOY 0x1000e920
// conditions

// The classes C_leak_detector counts
enum {
    LEAK_JOY_BASE,
    LEAK_JOY,
    LEAK_EFFECT,
    LEAK_NUM_CLASSES,
};

// Counts the objects and references of each class and reports those not released when the DLL is unloaded
class C_leak_detector {
    int refs[LEAK_NUM_CLASSES];
    int objects[LEAK_NUM_CLASSES];
    bool enabled;                   // CreateJoyBase's JOY_BASE_LEAK_REPORT

public:
    C_leak_detector();
    ~C_leak_detector();
    void Enable() { enabled = true; }
    void AddObject(int type) { objects[type]++; }
    void RemoveObject(int type) { objects[type]--; }
    void AddRef(int type) { refs[type]++; }
    void RemoveRef(int type) { refs[type]--; }
};

// SYNTHETIC: IJOY 0x10001020
// $E3

// SYNTHETIC: IJOY 0x10001030
// $E2
