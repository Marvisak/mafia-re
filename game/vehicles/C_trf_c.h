#pragma once

#include "actors/C_actor.h"
#include "actors/C_animations.h"

class C_car;
class C_driver;
class C_human;
class C_roads;
struct S_car_node;
class I3D_model;

// The versions of C_traffic_car's data (LoadData reads 4 and 5) and of its savegame (the names are ours)
#define TRAFFIC_CAR_DATA_VERSION 5
#define TRAFFIC_CAR_SAVEGAME_VERSION 1

// The civil mask of the players' models the mafia's cars take their drivers from (the name is a guess)
#define TRAFFIC_CIVILMASK_MAFIA 0x20

// The count of the names' order name_order holds (the name is ours)
#define TRAFFIC_NAME_ORDER_SIZE 100

// The traffic's cars (PS2 C_traffic_car, C_trf_c.cpp), 0x26c bytes (PS2's 0x290): an actor of the mission's scene that
// drives a set of cars (elems, taken from a pool per car name) along the mission's roads around the camera. The
// functions are declared in PS2's order.
// VTABLE: GAME 0x624c98
class C_traffic_car : public C_actor
{
public:
    // A car of the traffic's lists (PS2 C_traffic_car::S_ELEMENT; the names are ours), 0x158 bytes (NoTakMiTeda's new,
    // cleared with memset after the animation machine's constructor)
    struct S_ELEMENT
    {
        bool active;                    // 0x0, in the game: Update ticks the active ones, GameDone deactivates them
        I3D_frame *frame;               // 0x4
        // 0x8, DeactivateElem gives the frame back (and the driver's model linked to it) where swapped is set: the
        // frame before the temporary car took the element's place (the name is a guess)
        I3D_frame *orig_frame;
        C_car *car;                     // 0xc
        // 0x10, DeactivateElem: car = it where swapped is set, removing the temporary car; AI and HulaaaaaMuf look at
        // it instead of car where it is set (the name is a guess)
        C_car *orig_car;
        C_driver *driver;               // 0x14
        float camera_dist;              // 0x18, AI's
        // 0x1c and 0x20, the models of the men in the car's seats 0 and 1 (GameInit's, NoTakMiTeda's)
        I3D_model *driver_model;
        I3D_model *passenger_model;
        // 0x24, 0x128 bytes: its empty destructor makes the element's implicit one the copy at 0x4ab900
        C_animations_machine_de_luxe anims;
        bool door_anim_on;               // 0x14c, ChodDoRici's: the driver walked to the car and opened its door
        bool driver_out;               // 0x14d, Corovacka's
        bool getting_in;               // 0x14e
        // 0x14f, GameInit copies it from the name's no_lane_change, NoTakMiTeda sets it; AI orders DRIVER_ORDER_PARK
        // and lane changes only for elements without it (the name is a guess)
        bool no_lane_change;
        bool police;                    // 0x150, the name's: the traffic's police count it
        // 0x151, DeactivateElem gives the element orig_car and orig_frame back and removes the temporary car; Update
        // skips such an element; nothing sets it on the PC (the name is a guess)
        bool swapped;
        bool taken_over;               // 0x152, set once the car is replaced by a copy
        uchar picked;              // 0x153, ActivateElems takes a car of a name's pool with it clear
        bool external;               // 0x154, the element's driver and car are its own (DeactivateElem)
        bool mafia;                     // 0x155, the name's: the traffic's mafia count it, false for a police car
    };
    // An element of v_mafian (PS2 C_traffic_car::S_MAFIAN), 0xc bytes (the names are ours)
    struct S_MAFIAN
    {
        C_car *car;                     // 0x0
        C_human *human1;                // 0x4
        C_human *human2;                // 0x8, NULL for a car with one mafioso
    };
    // An element of v_bridges (PS2 C_traffic_car::S_BRIDGE), 8 bytes: GameInit's, a bridge and the road node it is at
    // (the names are ours)
    struct S_BRIDGE
    {
        C_actor *bridge;                // 0x0
        ushort node;                    // 0x4
    };
    // A car's name in the traffic (the names are ours), 0x20 bytes, the data's records: a model's name with its weight,
    // how many colours it has, and who drives it
    struct S_CAR_NAME
    {
        char name[0x14];                // 0x0, the model's
        float weight;                   // 0x14, its share of the traffic's cars
        int max_colors;                 // 0x18, GameInit compares the model's colours with it
        bool police;                    // 0x1c, its share counts with police_coefff
        bool no_lane_change;                // 0x1d, GameInit gives it to the element's (the name is a guess)
        bool mafia;                     // 0x1e, its share counts with mafian_coefff (not in the data's version 4)
    };

    C_traffic_car();
    virtual ~C_traffic_car();
    virtual bool Init(I3D_frame *frm);
    virtual void ChangeState();
    // The traffic's cars hidden or shown (PS2 name, Czech slang; static, the bool in cl): C_game::SetTrafficVisible's
    static void Scipni(bool hide);
    virtual void DuplicateFrom(C_actor *act);
    // Empty, as PS2's: its slot points at the linker's folded empty function of the out-of-line kind (0x4aabe0), this
    // file's copy
    virtual void Death();
    virtual bool SaveData(C_chunk *chunk);
    virtual bool LoadData(C_chunk *chunk);
    // PS2's Collision, false: the PC's takes its three vectors by value (twelve dwords), so it doesn't override
    // C_actor's and takes the vtable's last slot (the parameters' names are C_actor's)
    virtual bool Collision(C_actor *act, S_vector v1, S_vector v2, S_vector v3, float f, I3D_frame *frm);
    virtual void NetDirect(uint time);
    // PS2 names, the parameters' types PS2's (their names ours)
    void DeactivateElem(int index, bool game_done);
    bool CheckCameraDistance(int index, const S_vector &pos);
    bool ActivateElems(bool update, int index);
    void SetupLanes(std::vector<S_car_node> *path, C_roads *rn, int slot, int lane_choice);
    bool PrepareNextDir(int index, bool count_road);
    bool GetNewPosInfo(ushort &node, ushort &crossing);
    bool FindLastCrossing(ushort &crossing, int &dir);
    bool FindNodesIndex(ushort &node, ushort &crossing, int &dir);
    // Whether the position is in reach of the camera (the name is ours)
    bool IsInReach(const S_vector &pos, float radius);
    void ClearBlocking(int index, int i);
    // The crossings an element's car holds on its path, AI's (the name is ours)
    void UpdateLockCrosses(int i, S_ELEMENT *elem, C_driver *drv);
    virtual void AI(uint time);
    void LockCrossing(int index, int i);
    virtual void Update(uint time);
    virtual void GameInit();
    virtual void GameDone();
    // The model of a traffic car's driver the player throws out of the car (PS2 name, Czech), which the traffic
    // gives up, NULL for a car not of the traffic's (static: the car in ecx)
    static I3D_frame *Corovacka(C_car *car);
    // The parked cars (PS2 names), which C_traffic_generator::TryGoToAssHole sends pedestrians to
    static std::vector<S_ELEMENT *> &GetParkingCars();
    // The model of a pedestrian walks to the car (PS2 name, Czech; static, the model in ecx,
    // the car in edx)
    static bool ChodDoRici(I3D_model *model, C_car *car);
    // PS2 name (static; the parameters' types PS2's, their names ours)
    static void HulaaaaaMuf(C_actor *act, std::vector<C_car *> &cars, int max_cars, bool in_front, C_car *car,
        float range_sq);
    // The traffic car's driver gets angry at the car that hit it (PS2 names, Czech slang;
    // static, the traffic's car in ecx, the actor in edx, the hit's strength on the stack)
    static void CoDelasTyCuraku(C_car *car, C_actor *act, float f);
    static void CoDelasTyCuraku1(C_car *car, C_actor *act, float f);
    // A count of the traffic's down by one, at least 0 (PS2 name, Czech slang; static: C_shvestky::TickDoRiciActors
    // calls it with nothing in ecx, PS2's with nothing in a0)
    static void ChlupatejVystrik();
    // The traffic's other count down by one, at least 0 (PS2 name; static)
    static void MafianVystrik();
    // PS2 name (static; the parameters' names are ours)
    static void Krles(C_actor *act1, C_actor *act2);
    // The car the human gets into, the traffic's car he takes over (PS2 name, Czech slang;
    // static, the car in ecx): NULL where he can't have it
    static C_car *SebraliMiKaaaruSvine(C_car *car);
    // The traffic's cars on the bridge (PS2 name; static, the bridge in ecx), which C_bridge::AI waits to leave it
    // before it raises it
    static int GetBridgeCarCount(C_actor *bridge);
    virtual bool IsPossibleColl(C_actor *act, S_vector v1, S_vector v2, float f, float &dist, C_actor **coll);
    virtual bool Hit(int type, const S_vector &v1, const S_vector &v2, const S_vector &v3, float f, C_actor *act,
        uint u, I3D_frame *frm);
    // PS2 name: the car of the parking cars that would run the point over (this isn't read)
    C_car *ChcesMeSejmout(const S_vector &pos);
    // PS2 name (Czech; PS2's takes a bool)
    void TakATedSiVasKupim_Vsecky();
    // A traffic car hit by a tile (PS2 name, Czech; static)
    static void DostalJsemRanuKachlou(C_car *car, I3D_frame *frm);
    // PS2 name (Czech; static, the car in ecx)
    static bool NoTakMiTedaDajTuPleckuJaJuOdvezu(C_car *car);
    // PS2 name (Czech slang)
    void VypraskeeeKaaaru(C_actor *act);
    virtual int SaveGameGetSize();
    virtual bool SaveGameSave(void **buf);
    virtual bool SaveGameLoad(void **buf);

private:
    void RecompilePath(int slot);
    bool ChoosePooledCar(int slot);

    // The members (the names are ours)
    // 0x70, GameInit sets it, nothing clears it; AI activates and culls cars every 350 ms only while it is set, and
    // takes the camera at its end otherwise (the name is a guess)
    bool spawn_enabled;
    S_ELEMENT **elems;                  // 0x74, the cars the traffic drives, num_elems of them (NULL for a free slot)
    int unknown_78;                     // 0x78, 0 from GameInit, nothing reads it
    // 0x7c and 0x80, per car name (num_names of them) its pool of cars, an array of pool_sizes' count
    S_ELEMENT **pools;
    int *pool_sizes;
    int name_order[TRAFFIC_NAME_ORDER_SIZE]; // 0x84, the names' order ActivateElems takes new cars by
    int name_order_index;                    // 0x214, the next of name_order
    int num_active;                     // 0x218, the active cars of elems, which Update ticks
    // DuplicateFrom's fields
    int data_num_elems;                    // 0x21c
    int num_elems;                      // 0x220, the data's car count times elems_coefff
    float remove_dist;                  // 0x224, 180 from the constructor
    float reach_min;                  // 0x228, 150 from the constructor
    float reach_max;                  // 0x22c, 170 from the constructor
    float reach;                        // 0x230, the radius around the camera the traffic's cars live in
    // The names PS2's LoadData reads and DuplicateFrom copies, num_names of them
    S_CAR_NAME *names;                  // 0x234
    int num_names;                      // 0x238
    // 0x23c and 0x248, the camera's position and direction, which AI copies each frame
    S_vector cam_pos;
    S_vector cam_dir;
    C_roads *roads;                     // 0x254, the mission's (GameInit's)
    C_human *player;                    // 0x258, the game's (GameInit's)
    bool unknown_25c;                   // 0x25c, GameInit sets it at its end, nothing reads it
    uint spawn_timer;                   // 0x260, a time in ms, which AI counts to 350
    uchar unknown_264[4];               // 0x264, between two dwords, nothing reads it
    uint lane_change_timer;                    // 0x268, a time in ms

public:
    // The class's statics (PS2 names), the counts ChlupatejVystrik and MafianVystrik count down
    static int chlupac_count;
    static int mafian_count;
    // Scipni's (the traffic hidden: AI and Update do nothing) and DejSiZatimSlofiiika's (PS2 names)
    static bool scipni_vcil;
    static bool dame_slofika_vcil;
    // The coefficients (PS2 names): C_game::DoneIntern sets them to 1 after the pedestrians' two ratios, as PS2's;
    // GameInit reads them, PS2's G_LoadSaveClass::FreerideSetupFromScript sets them
    static float elems_coefff;
    static float mafian_coefff;
    static float police_coefff;
    static int cores_count;
    // The file's six vectors, in their initializers' order (0x4aa4a0 to 0x4aa760; PS2 names)
    static std::vector<S_ELEMENT *> v_elems_external;
    static std::vector<S_BRIDGE> v_bridges;
    // The traffic's cars
    static std::vector<S_ELEMENT *> v_elems;
    static std::vector<S_ELEMENT *> v_elems_parking;
    static std::vector<C_car *> v_car_corovacka;
    static std::vector<S_MAFIAN> v_mafian;
    // Its accessor (the name is ours), whose copy is among C_sledovacka.cpp's
    // FUNCTION: GAME 0x4a9ca0
    static std::vector<S_ELEMENT *> &GetElems()
    {
        return v_elems;
    }
};

// SYNTHETIC: GAME 0x4aa810
// C_traffic_car::`scalar deleting destructor'

// The element's implicit destructor, DeactivateElem's (the animation machine's empty one at 0x24), and its implicit
// constructor, GameInit's (its arrays' vector constructor iterator; NoTakMiTeda's new)
// SYNTHETIC: GAME 0x4ab900
// ??1S_ELEMENT@C_traffic_car@@QAE@XZ

// SYNTHETIC: GAME 0x4b8000
// ??0S_ELEMENT@C_traffic_car@@QAE@XZ

// The file's templates after SaveGameLoad: the crossings' size() (0x4bc1c0, the linker's copy of every file's), the
// locks' size(), erase(P), clear() (C_traffic_car::AI's, its erase inlined) and the copy erase inlines, and the
// bridges' erase (0x4bc2c0, folded with other vectors' of 8-byte elements)
// TEMPLATE: GAME 0x4bc1f0
// ?size@?$vector@US_LOCKCROSS@@V?$allocator@US_LOCKCROSS@@@std@@@std@@QBEIXZ

// TEMPLATE: GAME 0x4bc220
// ?erase@?$vector@US_LOCKCROSS@@V?$allocator@US_LOCKCROSS@@@std@@@std@@QAEPAUS_LOCKCROSS@@PAU3@@Z

// TEMPLATE: GAME 0x4bc280
// ?clear@?$vector@US_LOCKCROSS@@V?$allocator@US_LOCKCROSS@@@std@@@std@@QAEXXZ

// TEMPLATE: GAME 0x4bc300
// ?copy@std@@YIPAUS_LOCKCROSS@@PAU2@00@Z

// The guard the destructors of C_trf_c.cpp's static vectors test and set, a bit each, as our PDB names it: the name
// holds while no other file has a $S72
// GLOBAL: GAME 0x63d864
// $S72
