#pragma once

#define WIN32_LEAN_AND_MEAN
// The DirectInput 7 interfaces: the JoyBase constructor passes 0x700 to DirectInputCreateEx
#define DIRECTINPUT_VERSION 0x0700

#include <windows.h>
#include <dinput.h>
#include <types.h>

// No build has symbols for IJoy (the PS2 and Xbox builds don't use DirectInput), but two sources have names. PS2's
// game code keeps its joysticks in a vector<C_Joy *>. H&D Deluxe's source has the client code of an earlier version
// of the library, compiled out: CreateJoyBase; C_JoyBase with GetDeviceCount and CreateJoy; C_Joy with SetDeadZone,
// Update, GetState, GetInfoStruct, GetButtonsState, GetAxisState, GetPOVState, GetButtonName, GetAxisName, GetPOVName
// and CreateEffect; C_FF_effect with SetEffect, SetCondition, UpdateEffect and Play; S_joy_state with x, buttons, pov
// and pov_centered; S_joy_info's three counts; S_condition's members; JOY_X to JOY_RZ and FF_SPRING. Those names are
// the original's. Every other name here is a guess made after them, the methods' from what they do; which of the five
// update methods was UpdateEffect is one too (the one called where H&D calls it, after SetEffect and SetCondition).
// The methods are declared in vtable order.

class C_Joy;
class C_FF_effect;

// What C_JoyBase::GetInfoStruct and C_Joy::GetInfoStruct return
struct S_joy_info {
    const char *name;           // DIDEVICEINSTANCE::tszInstanceName
    const char *product;        // DIDEVICEINSTANCE::tszProductName
    int axis_count;
    int buttons_count;
    int POVs_count;
    bool force_feedback;
    int type;                   // JOY_TYPE_*
};

// S_joy_info::type: DirectInput's joystick subtypes (DIDEVTYPEJOYSTICK_*, with the same values)
enum {
    JOY_TYPE_NONE = 0,          // none of them
    JOY_TYPE_UNKNOWN = 1,
    JOY_TYPE_TRADITIONAL = 2,
    JOY_TYPE_FLIGHTSTICK = 3,
    JOY_TYPE_GAMEPAD = 4,
    JOY_TYPE_RUDDER = 5,
    JOY_TYPE_WHEEL = 6,
    JOY_TYPE_HEADTRACKER = 7,
};

// What GetAxisInfo returns
struct S_joy_axis_info {
    const char *name;
    bool ff_actuator;           // DIDOI_FFACTUATOR
    uint ff_force_resolution;
    uint ff_max_force;
    uint aspect;                // JOY_ASPECT_*, or the DIDOI_ASPECT* bits if none of them
};

enum {
    JOY_ASPECT_ACCELERATION = 1,
    JOY_ASPECT_FORCE = 2,
    JOY_ASPECT_POSITION = 3,
    JOY_ASPECT_VELOCITY = 4,
};

// The axes C_Joy's methods take, in DIJOYSTATE2's order, JOY_SLIDER1 the last
enum {
    JOY_X,
    JOY_Y,
    JOY_Z,
    JOY_RX,
    JOY_RY,
    JOY_RZ,
    JOY_SLIDER0,
    JOY_SLIDER1,
    JOY_NUM_AXES,
};

enum {
    JOY_NUM_POVS = 4,
    JOY_NUM_BUTTONS = 128,
};

// The state C_Joy::Update computes. The axes are scaled to -1..1 (0..1 with JOY_AXIS_POSITIVE), the POVs are angles
// in radians.
struct S_joy_state {
    float x, y, z;
    float rx, ry, rz;
    float slider[2];
    float pov[JOY_NUM_POVS];
    bool pov_centered[JOY_NUM_POVS];
    uint buttons[JOY_NUM_BUTTONS / 32]; // one bit per button
};

// C_Joy::SetAxisMode
enum {
    JOY_AXIS_RELATIVE = 1,      // the change since the last update
    JOY_AXIS_INVERT = 2,
    JOY_AXIS_POSITIVE = 4,      // 0..1 instead of -1..1
    JOY_AXIS_RAW = 8,           // DIPROPCALIBRATIONMODE_RAW, not scaled
    JOY_AXIS_MODES = 0xf,       // all of them: SetAxisMode refuses other bits, GetAxisMode returns these
};

// C_Joy::Update
enum {
    JOY_UPDATE_RESET = 1,       // a device that can't be read reports nothing pressed
};

// C_Joy::GetFFState
enum {
    JOY_FF_ACTUATORS_OFF = 0x1,
    JOY_FF_ACTUATORS_ON = 0x2,
    JOY_FF_DEVICE_LOST = 0x4,
    JOY_FF_EMPTY = 0x8,
    JOY_FF_PAUSED = 0x10,
    JOY_FF_POWER_OFF = 0x20,
    JOY_FF_POWER_ON = 0x40,
    JOY_FF_SAFETY_SWITCH_OFF = 0x80,
    JOY_FF_SAFETY_SWITCH_ON = 0x100,
    JOY_FF_STOPPED = 0x200,
    JOY_FF_USER_SWITCH_OFF = 0x400,
    JOY_FF_USER_SWITCH_ON = 0x800,
};

// C_Joy::SendFFCommand, in alphabetical order like the DISFFC_* flags they stand for
enum {
    JOY_FF_CONTINUE = 1,
    JOY_FF_PAUSE = 2,
    JOY_FF_RESET = 3,
    JOY_FF_SET_ACTUATORS_OFF = 4,
    JOY_FF_SET_ACTUATORS_ON = 5,
    JOY_FF_STOP_ALL = 6,
};

// The effect types, in the order of the effect table IJoy fills from EnumEffects
enum {
    FF_CONSTANT_FORCE,
    FF_RAMP_FORCE,
    FF_SQUARE,
    FF_SINE,
    FF_TRIANGLE,
    FF_SAWTOOTH_UP,
    FF_SAWTOOTH_DOWN,
    FF_SPRING,
    FF_DAMPER,
    FF_INERTIA,
    FF_FRICTION,
    FF_FILE,                    // the effects of a .ffe file
    FF_NONE,
    FF_NUM_TYPES = FF_FILE,
};

// What C_FF_effect::GetEffectCaps returns
struct S_joy_effect_caps {
    bool supported;
    bool dead_band;             // DIEFT_DEADBAND
    bool saturation;            // DIEFT_SATURATION
    bool pos_neg_saturation;    // DIEFT_POSNEGSATURATION
    bool pos_neg_coefficients;  // DIEFT_POSNEGCOEFFICIENTS
    bool static_direction;      // DIEFFECTINFO::dwStaticParams
    bool static_duration;
    bool static_envelope;
    bool static_gain;
    bool static_type_specific;
    bool dynamic_direction;     // DIEFFECTINFO::dwDynamicParams
    bool dynamic_duration;
    bool dynamic_envelope;
    bool dynamic_gain;
    bool dynamic_type_specific;
};

// C_FF_effect::SetCondition, the fields of DICONDITION scaled to -1..1 (the saturations and the dead band to 0..1)
struct S_condition {
    float offset;
    float pos_coeff;
    float neg_coeff;
    float pos_sat;
    float neg_sat;
    float dead_band;
};

// C_FF_effect::GetStatus
enum {
    FF_STATUS_PLAYING = 1,
    FF_STATUS_EMULATED = 2,
};

// C_JoyBase::CreateJoy's flags
enum {
    JOY_BACKGROUND = 1,         // DISCL_BACKGROUND: the device is read while the window is inactive too
};

// VTABLE: IJOY 0x1000d0d0
class C_JoyBase {
public:
    // FUNCTION: IJOY 0x10001770
    virtual ~C_JoyBase() {}
    virtual uint AddRef() = 0;
    virtual uint Release() = 0;
    virtual const char *GetAxisName(int device, int axis) = 0;
    virtual bool GetAxisInfo(int device, int axis, S_joy_axis_info *info) = 0;
    virtual const char *GetButtonName(int device, int button) = 0;
    virtual int GetDeviceCount() = 0;
    virtual IDirectInput7A *GetDirectInput() = 0;
    virtual bool GetInfoStruct(S_joy_info *info, int device) = 0;
    virtual const char *GetPOVName(int device, int pov) = 0;
    virtual bool RunControlPanel() = 0;
    virtual bool CreateJoy(C_Joy **joy, int device, uint flags) = 0;
};

// VTABLE: IJOY 0x1000d1c0
class C_Joy {
public:
    // FUNCTION: IJOY 0x100023a0
    virtual ~C_Joy() {}
    virtual uint AddRef() = 0;
    virtual uint Release() = 0;
    virtual float GetDeadZone(int axis) = 0;
    virtual bool SetDeadZone(int axis, float dead_zone) = 0;
    virtual float GetDIDeadZone(int axis) = 0;
    virtual bool SetDIDeadZone(int axis, float dead_zone) = 0;
    virtual float GetSaturation(int axis) = 0;
    virtual bool SetSaturation(int axis, float saturation) = 0;
    virtual float GetDISaturation(int axis) = 0;
    virtual bool SetDISaturation(int axis, float saturation) = 0;
    virtual uint GetAxisMode(int axis) = 0;
    virtual bool SetAxisMode(int axis, uint mode) = 0;
    virtual float GetAxisState(int axis) = 0;
    virtual bool IsButtonDown(int button) = 0;
    virtual bool IsButtonPressed(int button) = 0;
    virtual uint GetButtonsState(int group) = 0;
    virtual uint GetButtonsPressed(int group) = 0;
    virtual bool GetPOVState(float *angle, int pov) = 0;
    virtual bool GetPOVChanged(float *angle, int pov) = 0;
    virtual bool GetState(S_joy_state *state) = 0;
    virtual bool GetStateChanges(S_joy_state *state) = 0;
    virtual bool Update(uint flags) = 0;
    virtual const char *GetAxisName(int axis) = 0;
    virtual bool GetAxisInfo(int axis, S_joy_axis_info *info) = 0;
    virtual const char *GetButtonName(int button) = 0;
    virtual bool GetInfoStruct(S_joy_info *info) = 0;
    virtual const char *GetPOVName(int pov) = 0;
    virtual bool RunControlPanel() = 0;
    virtual bool SetAutoCenter(bool on) = 0;
    virtual float GetGain() = 0;
    virtual bool SetGain(float gain) = 0;
    virtual bool GetFFState(uint *state) = 0;
    virtual bool SendFFCommand(int command) = 0;
    virtual bool CreateEffect(C_FF_effect **effect) = 0;
};

// VTABLE: IJOY 0x1000d2d4
class C_FF_effect {
public:
    // FUNCTION: IJOY 0x100045a0
    virtual ~C_FF_effect() {}
    virtual uint AddRef() = 0;
    virtual uint Release() = 0;
    virtual bool Play(uint iterations, bool solo) = 0;
    virtual bool Stop(bool unload) = 0;
    virtual bool SetEffect(int type, float direction, uint duration, float gain, const char *file_name,
        const void *data) = 0;
    virtual bool SetAxes(int num_axes, const uchar *axes) = 0;
    virtual bool SetGain(float gain, bool update) = 0;
    virtual bool UpdateGain() = 0;
    virtual bool SetDirection(float direction, bool update) = 0;
    virtual bool UpdateDirection() = 0;
    virtual bool SetDuration(uint duration, bool update) = 0;
    virtual bool UpdateDuration() = 0;
    virtual bool SetEnvelope(float attack_level, uint attack_time, float fade_level, uint fade_time,
        bool update) = 0;
    virtual bool UpdateEnvelope() = 0;
    virtual bool SetConstantForce(float magnitude, bool update) = 0;
    virtual bool SetRampForce(float start, float end, bool update) = 0;
    virtual bool SetPeriodic(float magnitude, float offset, float invert, uint period, bool update) = 0;
    virtual bool SetCondition(const S_condition *condition_0, const S_condition *condition_1, bool update) = 0;
    virtual bool UpdateEffect() = 0;
    virtual bool GetEffectCaps(S_joy_effect_caps *caps, int type) = 0;
    virtual int GetType() = 0;
    virtual bool GetStatus(uint *status) = 0;
};

// CreateJoyBase's flags
enum {
    JOY_BASE_LEAK_REPORT = 1,   // report the objects not released when the DLL is unloaded
};

// hinstance and hwnd must not be NULL. direct_input is a DirectInput object to share (it gets an AddRef), or NULL to
// have the JoyBase create its own. flags are JOY_BASE_*.
extern "C" bool EXPORT CreateJoyBase(C_JoyBase **joy_base, HINSTANCE hinstance, HWND hwnd, IDirectInput7A *direct_input,
    uint flags);

// The game links the import library as a default library, which its first object asks for after the C++ library: the
// thunks follow libcp's objects, before rw_data's. CMake defines ijoy_EXPORTS for the DLL's own build, which must not
// ask for it.
#ifndef ijoy_EXPORTS
#pragma comment(lib, "IJoy.lib")
#endif
