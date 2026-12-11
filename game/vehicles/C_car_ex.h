#pragma once

#include "vehicles/C_car.h"

#include <vector>

// A flap of the model (PS2 C_car_ex::S_clap, 0x38 bytes; the frames named "~C"), which Update opens and closes:
// GameInit's cbEnumProp makes one for each, with the frame's place and rotation at that time (the names are ours)
struct S_clap
{
    I3D_frame *frm;                     // 0x0
    // 0x4, true: the frame swings about axis ("~CR"), false: it slides along it
    uchar rotate;
    S_vector axis;                      // 0x8
    float phase;                        // 0x14, the shake's angle, 0 to 2 pi, from a random one
    // 0x18, how far: the property's number in mm, or in degrees for a swing (in radians)
    float amplitude;
    S_vector pos;                       // 0x1c, the frame's position, which GameDone puts it back to
    S_quat rot;                         // 0x28, the frame's rotation, GameDone's too
};

// A hanging part of the exhaust (PS2 S_exh_top, 0x18 bytes; the frames named "~E"), which Update swings
struct S_exh_top
{
    I3D_frame *frm;                     // 0x0
    float phase;                        // 0x4, the swing's angle, 0 to 2 pi, from a random one
    S_quat rot;                         // 0x8, the frame's rotation, which GameDone puts it back to
};

// A frame's dynamic collision (PS2 S_dyn_coll, 0x10 bytes; the frames named "~DCC"), which GameDone takes out again
struct S_dyn_coll
{
    tDynamicCollObject *coll;           // 0x0
    I3D_frame *frm;                     // 0x4
    S_matrix *matrix;                   // 0x8, the collision's (coll->matrix)
    S_matrix *inv_matrix;               // 0xc, its inverse's
};

// The cars with dynamic collisions (PS2 C_car_ex, C_car_ex.cpp, whose S_dyn_coll they are), a car, 0x227c bytes
// (PS2's 0x24f0), which C_mission::CreateActor makes for ACTOR_CAR_EX: the trucks one can stand on, whose flaps and
// exhaust parts shake with the engine.
// VTABLE: GAME 0x6237d4 C_Vehicle
// VTABLE: GAME 0x6237d8 C_actor
class C_car_ex : public C_car
{
public:
    C_car_ex();
    virtual ~C_car_ex();
    // The vtable's other overrides (the slots' names are C_actor's)
    virtual void Update(uint time);
    virtual bool Init(I3D_frame *frm);
    virtual bool SaveData(C_chunk *chunk);
    virtual bool LoadData(C_chunk *chunk);
    // The base's: the original's jumps there
    virtual void DuplicateFrom(C_actor *act);
    virtual void GameInit();
    virtual void GameDone();
    // A human onto the truck's back and off it (PS2 names; DC most likely the dynamic collisions)
    void DCAddPerson(C_human *human);
    void DCDelPerson(C_human *human);

    // The accessors whose copies are among those at the end of the file at 0x460a50 (the names are ours): whether a
    // human can get into the truck, the scripts' HUMAN_ENTERTOTRUCK's test
    // FUNCTION: GAME 0x47b6d0
    bool CanUseTruck() const
    {
        return has_truck_pos && dyn_colls;
    }

    // 0x221c, 0x222c: what GameInit's walk of the model finds (PS2 0x2490, 0x24a0)
    std::vector<S_clap> claps;          // 0x221c
    std::vector<S_exh_top> exh_tops;    // 0x222c
    bool has_truck_pos;                  // 0x223c, CanUseTruck's
    // Where C_human::_intern_UseCarTruck places a human on the truck, in its frame (the names are ours)
    S_vector truck_pos;                 // 0x2240
    S_vector truck_dir;                 // 0x224c
    // 0x2258 (PS2 0x24b4), the collisions on the truck, which C_human::GameDone takes a human's out of
    // (g_collision::DynGetOut; the name is ours)
    std::vector<tDynamicCollObject *> *dyn_colls;
    std::vector<S_dyn_coll> dcs;        // 0x225c, the frames' collisions ("~DCC"), taken out in GameDone
    std::vector<C_human *> persons;     // 0x226c, the humans on the truck: DCAddPerson, DCDelPerson

    // Accessors for the code outside the class (the names are ours): inline at every call, no copy of them is left
    std::vector<S_clap> &GetClaps()
    {
        return claps;
    }
    std::vector<S_exh_top> &GetExhTops()
    {
        return exh_tops;
    }
    void SetHasTruckPos(bool b)
    {
        has_truck_pos = b;
    }
    const S_vector &GetTruckPos() const
    {
        return truck_pos;
    }
    void SetTruckPos(const S_vector &value)
    {
        truck_pos = value;
    }
    const S_vector &GetTruckDir() const
    {
        return truck_dir;
    }
    void SetTruckDir(const S_vector &value)
    {
        truck_dir = value;
    }
    std::vector<tDynamicCollObject *> *GetDynColls() const
    {
        return dyn_colls;
    }
    void SetDynColls(std::vector<tDynamicCollObject *> *value)
    {
        dyn_colls = value;
    }
};

// The flaps' insert(P, n, x), which cbEnumProp's push_back calls (the exhaust's, at 0x430470, is a folded copy
// of the same size: the by-name marker of S_AXLE's insert in g_loadsave.h)
// TEMPLATE: GAME 0x430150
// ?insert@?$vector@US_clap@@V?$allocator@US_clap@@@std@@@std@@QAEXPAUS_clap@@IABU3@@Z

// GameDone's clear() of the flaps: their erase(F, L), and of the exhaust parts: the copy its inlined erase calls
// TEMPLATE: GAME 0x430100
// ?erase@?$vector@US_clap@@V?$allocator@US_clap@@@std@@@std@@QAEPAUS_clap@@PAU3@0@Z

// TEMPLATE: GAME 0x430770
// ?copy@std@@YIPAUS_exh_top@@PAU2@00@Z

// SYNTHETIC: GAME 0x42e2e0
// C_car_ex::`scalar deleting destructor'
