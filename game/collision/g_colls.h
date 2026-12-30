#pragma once

#include "Main.h"

#include <string.h>
#include <vector>

// For tDynamicCollObject's I3D_bbox: every includer has the engine's math anyway, right after this header at the latest
#include "I3D/I3d_math.h"
#ifdef GAME_RAILWAY_PASSENGER
#include "vc6_inlining.h"
#endif

class I3D_frame;

struct S_matrix;

struct S_vector;

struct tCBoxParam;

struct tCLineParam;

struct tCollTreeLevel;

struct tCollisionLevel;

struct tCSphereParam;

struct tDynamicPolicko;

struct g_volume_triface;

struct tgcPanak2;

// The collision tests' two masks (TestSphereB's, TestLineV's, TestLineH's, TestDBox's flags and flags2, ...). The first
// is of the moving objects' flags (DYNCOLLF_*, tDynamicCollObject::flags): LineInDynamics and the other tests of the
// moving objects (TestLineHDynamic's, TestLineInVehicle's and FindDynamicCollsInLine's too) leave out each object whose
// flags have a bit of it, COLF_ALL all of them (the tests then skip the moving objects' grid). The second is of the
// level's volumes' flags (VOLF_*, g_c_glob.h; the tests add VOLF_DISABLED), its bits below named by the traffic they
// pass or block; COLF_ALL there skips the level in TestSphereB and TestDBox (the names are ours).
#define COLF_ALL 0xffffffff
#define COLF2_SEE_THROUGH 0x100000          // the sight and camera lines pass (the name is a guess)
#define COLF2_PLAYER_ONLY 0x80000           // only the player's car and body collide with it
#define COLF2_VEHICLE_ONLY 0x800000         // only vehicles collide with it, humans pass
// The second flags of the player's lines from the camera, the shot's and the aim's (C_player's AI_walk, AI_drive and
// AI_car_fire). TestLineHStatic leaves the volumes with COLF2_SHOT_PASS_HALF out only half the time, at random.
#define COLF2_SHOT_PASS_HALF 0x200000       // the shots pass it at random
#define COLF2_SHOT_PASS 0x400000            // the shots pass it (the name is a guess)

// tDynamicCollObject::type, by shape after the level's VOLTYPE_* (the names are ours): a sphere, a human's two
#define DYNCOLL_SPHERE 0x42
// The other types BoxInDynamic tests (the names are ours; nothing sets 0x41 or 0x44): 0x40 and 0x44 by the sphere, as
// 0x42, and 0x41 by the box
#define DYNCOLL_OBB 0x40
#define DYNCOLL_AABB 0x41
#define DYNCOLL_SPHERE_OUTSIDE 0x44
// An oriented box LineInVehicle tests from inside, in its own space (LineInAABoxInverted; the name is ours; nothing
// sets it)
#define DYNCOLL_OBB_INSIDE 0x45
// An upright cylinder, which SphereInVehicle tests by its circle in x and z: its sphere's position the axis's place,
// its radius cylinder_radius (the name is ours, after the level's VOLTYPE_CYLINDER, of the same value; the moving
// objects' grid has its cylinders as type 0x43)
#define DYNCOLL_CYLINDER 0x84
// The types only SphereInDynamics tests (the names are ours; nothing sets them): an upright cylinder of cylinder_radius
// around the sphere's position, tested by the move's horizontal part, and an oriented box as 0x40 whose inverse
// matrix also scales the sphere's radius (GetUScale), the normal turned back by RotateByNormMatrix
#define DYNCOLL_UPRIGHT_CYLINDER 0x43
#define DYNCOLL_OBB_SCALED 0x46
// The tracks' (C_game::CreateTrackEffect's): the blood's, which the humans' steps through take blood from
#define DYNCOLL_TRACK 0x48
// The scattered objects' (C_scatter's, the scatter their owner): LineInDynamicsInnerDyn passes a line's hit to
// the owner's LineHit (the name is ours)
#define DYNCOLL_SCATTER 0x47
// The bit every moving object's type has (0x40 to 0x48; not the vehicles' cylinder, 0x84), tested as a bit where
// DYNCOLL_OBB is the oriented box's whole type of the same value: TestSphereInVehicle asks the next test's
// callback about a hit object with it (the name is ours)
#define DYNCOLL_DYNAMIC 0x40
// tDynamicCollObject::flags (the names are ours: the categories the tests' exclusion masks name, by what sets them): a
// human's spheres, the lower one (the legs) and the upper one; ActivateColls puts in a dead human's upper one,
// UpdateDynColl moves the upper one of a dead human only and leaves out the lower one while lower_coll_off is set
#define DYNCOLLF_LOWER 0x1
#define DYNCOLLF_UPPER 0x2
// Set only with DYNCOLLF_SEAGULL (and UPPER) on the seagulls' box (C_seagull::GameInit); nothing reads it
#define DYNCOLLF_UNKNOWN_4 0x4
#define DYNCOLLF_SEAGULL 0x40000
#define DYNCOLLF_HUMAN 0x100
// The dogs' (C_dog::GameInit) and the attendants' (C_pumper::GameInit) two collisions (the name is a guess)
#define DYNCOLLF_DOG_PUMPER 0x100000
// The rail vehicles' and their passengers' (C_railway; the name is ours)
#define DYNCOLLF_RAIL 0x2000
// The vehicles' body collisions (C_Vehicle::GameInit); the wheels' lines leave it out
#define DYNCOLLF_VEHICLE 0x200
// A bottle's (C_bottle::GameInit)
#define DYNCOLLF_BOTTLE 0x400
// A physical thing's (C_PhThing::GameInit)
#define DYNCOLLF_PHTHING 0x800
// A box's (C_game::BoxPlacementAdd)
#define DYNCOLLF_BOX 0x1000
// The detectors' (C_detector) and the inter-city boxes' (C_game::InterCity_GameInit's) invisible volumes (a guess)
#define DYNCOLLF_TRIGGER 0x4000
// Left out of the police's lines from the human they fine or arrest, with DYNCOLLF_UPPER, DYNCOLLF_TRIGGER and
// DYNCOLLF_SEAGULL (C_entity::actionTick's POLICEACTION); nothing sets it
#define DYNCOLLF_UNKNOWN_10000 0x10000
// The physical things C_human drops and C_drop_in_weapon's, set after their GameInit
#define DYNCOLLF_DROPPED 0x80000
// The tracks' (C_game::CreateTrackEffect's, with DYNCOLLF_LOWER): the lines down of C_dog and C_pumper leave out every
// moving object but those with only it or DYNCOLLF_LOWER; C_bridge's box borrows it (the name is a guess)
#define DYNCOLLF_TRACK 0x200000

// A moving object's collision (PS2 tDynamicCollObject, 0x60 bytes), 0x48 bytes by the game's arrays of them; what it
// holds is known only in part
struct tDynamicCollObject
{
    uint type;                          // 0x0, DYNCOLL_* (the name is ours)
    I3D_frame *frame;                   // 0x4, the frame it is the collision of (the name is ours)
    uint flags;                         // 0x8, DYNCOLLF_* (the name is ours)
    // 0xc, the cell of the moving objects' grid it is in, NULL while it is in none (the name is ours): DynInsert puts it
    // into the cell of its sphere's position, DynErase takes it out
    tDynamicPolicko *cell;
    // 0x10, its sphere, an I3D_bsphere as bytes (I3d_common.h's, which this header can't include; the name is ours):
    // the detector's Update sets it, DynUpdate finds the object's cell by its position; its radius is the float at 0xc
    uchar bsphere[0x10];
    // 0x20, the radius of a DYNCOLL_UPRIGHT_CYLINDER's upright cylinder, whose axis goes through the sphere's position
    // (SphereInDynamics adds the moving sphere's radius to it; the name is ours)
    float cylinder_radius;
    // 0x24, the box the radar draws: an I3D_bbox, whose empty constructor the original calls out of line where the
    // inline budget has run out (C_pumper::GameInit's two new, C_railway::GameInit's new[], C_game::BoxPlacementAdd's
    // S_box_placement)
    I3D_bbox bbox;
    S_matrix *matrix;                   // 0x3c, the radar places the box by it
    S_matrix *inv_matrix;               // 0x40, matrix's inverse, a box's (C_game::BoxPlacementAdd; the name is ours)
    C_actor *owner;                     // 0x44, the actor whose collision it is (the name is ours)

    // PS2's, which clears it
    tDynamicCollObject()
    {
        memset(this, 0, sizeof(*this));
#ifdef GAME_RAILWAY_PASSENGER
        // GameInit calls the box constructor at 0x48ad62 before clearing each entry of the railway array.
        VC6_INLINE_BUDGET(2, bbox.IsValid());
#endif
    }
};

// g_collision_header::flags (the name is ours, after the command): DISABLECOLLS sets it
#define COLLHF_DISABLED 0x20
// The flags TickShoot tests (the names are ours; the flags overlay tDynamicCollObject::type): NewShoot keeps the frame
// of a glass or crash collision with COLLHF_DYNAMIC or COLLHF_NONFACE
#define COLLHF_DYNAMIC 0x40                 // DYNCOLL_DYNAMIC's bit: a moving object's, tracks too (their owner is NULL)
#define COLLHF_NONFACE 0x80                 // VOLF_NONFACE's bit: a level volume of VOLTYPE_* 0x80 to 0x84, frame at 0x4
// A surface that moves: C_bridge sets it on the collisions of its leaves (FindCollsByFrame); C_human::MovementIntern
// tests the ground again on the next move where it stands on one with it or COLLHF_DYNAMIC (the name is ours)
#define COLLHF_MOVING 0x10000
// A control signal's collision: a shot at it runs C_game::DestroyControlSignal, which PS2's tests the flag in again
#define COLLHF_CONTROL_SIGNAL 0x20000

// A collision of the level (PS2 g_collision_header): only its flags are known so far, the first dword, and the actor
// whose collision it is, which C_game::TickHydrant reads of what TestLineV returns (PS2 0x48, compared with ACTOR_CAR
// as an actor's type), so most likely this struct
struct g_collision_header
{
    union
    {
        uint flags;                     // 0x0, COLLHF_* (the name is ours)
        struct
        {
            uchar unknown_0[3];         // the flags' other bytes; the bits are read through flags
            uchar material;             // 0x3, the surface's, an index of materialList (MAT_*, g_material.h)
        };
    };
    I3D_frame *frame;                   // 0x4 (the name is ours)
    uchar unknown_8[0x3c];              // 0x8, the level volumes' headers have other layouts here; PC reads none of it
    C_actor *owner;                     // 0x44 (the name is ours)
};

// A contact of the sliding sphere test (_TestSphereSlide, 0x20 bytes; PC only, the names are ours): the plane the
// sphere slid along, where it touched it, and the collision touched where its flags have COLLHF_DYNAMIC, else NULL
struct S_slide_contact
{
    uchar plane[0x10];                  // 0x0, an S_plane (bytes: g_collision's constructor would build the array)
    uchar pos[0xc];                     // 0x10, an S_vector
    g_collision_header *coll;           // 0x1c
};

// A cell of the grid of the moving objects' collisions (PS2 tDynamicPolicko, Czech "little field"): its place in the
// grid and the objects in it (the members' names are ours)
struct tDynamicPolicko
{
    int x, y;                           // 0x0
    std::vector<tDynamicCollObject *> objects; // 0x8
};

// The grid of the moving objects' cells (0x1c bytes, the names are ours), which LoadCollision lays over the level's
// bounds: an object's cell is the one its sphere's position falls in, the last row and column taking what lies beyond
struct S_dyn_grid
{
    float min_x, min_z;                 // 0x0, the level's
    float cell_size_x, cell_size_z;     // 0x8
    uint width;                         // 0x10, the cells in a row
    uint height;                        // 0x14, the rows
    tDynamicPolicko **cells;            // 0x18, row by row, NULL where a cell has no objects
};

// The callback the next test asks about a moving object it hit (PS2's type: the object and the sphere test's
// tCSphereParam, returning a gcCallbackRet, an enum whose values the PC's callers don't show; the name is ours)
typedef int (*gcCallback)(tDynamicCollObject *obj, tCSphereParam *p);

// The collisions (PS2 g_collision; the file is a guess, PS2's g_colls.cpp), 0x2f0 bytes (LoadedLevel, the next of
// g_c_glob.cpp's globals, follows it; the constructor's last store is 0x2c4's). Only what main, the camera, the game,
// the script's commands and the collisions' tests use so far.
class g_collision
{
public:
    // Its copy is the file's last function before the file's end (0x5c4fa0)
    // FUNCTION: GAME 0x5c4fa0
    g_collision() : level(0), dyn_grid(NULL), next_coll_callback(0), next_coll_owner(0), next_coll_owners(0),
        num_next_coll_owners(0), step_actor(NULL)
    {
    }

    // A sphere of that radius moved from from along dir (PS2 names; the parameters' names are ours): where it stops
    // into pos, the surface's normal into normal where it isn't NULL. PS2 has TestSphereB in g_colls.cpp, the wrapper of
    // _TestSphereB, another file's.
    int TestSphereB(const S_vector &from, const S_vector &dir, float radius, S_vector *pos, S_vector *normal,
        uint flags, uint flags2);
    int _TestSphereB(const S_vector &from, const S_vector &dir, float radius, S_vector *pos, S_vector *normal,
        uint flags, uint flags2);
    // A line from from along dir (PS2 names; the parameters' names are ours, its flags most likely TestSphereB's):
    // nonzero for a hit, its place into pos and the surface's normal into normal. TestLineV is the wrapper of
    // _TestLineV, as TestSphereB is of _TestSphereB, which returns 0 at once without a level.
    int TestLineV(const S_vector &from, const S_vector &dir, S_vector *pos, S_vector *normal, uint flags,
        uint flags2);
    // The same against the moving objects' collisions too (PS2 name; PS2's wrappers are in the PC's order): the
    // collision hit, a g_collision_header, 0 for none, as TestLineV's
    int TestLineVInnerDyn(const S_vector &from, const S_vector &dir, S_vector *pos, S_vector *normal, uint flags,
        uint flags2);
    int _TestLineVInnerDyn(const S_vector &from, const S_vector &dir, S_vector *pos, S_vector *normal, uint flags,
        uint flags2);
    int _TestLineV(const S_vector &from, const S_vector &dir, S_vector *pos, S_vector *normal, uint flags,
        uint flags2);
    // A horizontal line (PS2 names), the same way; TestLineH is the wrapper of _TestLineH
    int TestLineH(const S_vector &from, const S_vector &dir, S_vector *pos, S_vector *normal, uint flags,
        uint flags2);
    int _TestLineH(const S_vector &from, const S_vector &dir, S_vector *pos, S_vector *normal, uint flags,
        uint flags2);
    // A line from from along dir against the level's static collisions only (PS2 name and parameters, their names
    // ours, as TestLineV's): the volume hit, 0 for none. flags2 is _TestLineV's second flags; no moving objects
    int TestLineHStatic(const S_vector &from, const S_vector &dir, S_vector *pos, S_vector *normal, uint flags2);
    // The level's collisions of a frame into colls (PS2 name), and their number
    uint FindCollsByFrame(I3D_frame *frm, std::vector<g_collision_header *> &colls);
    // The level's static collisions within radius of pos whose material is from mat_min to mat_max, into colls (PS2
    // name; the parameters' names are ours), which C_game::NewExplosion calls
    void FindStaticCollsInLocality(const S_vector &pos, float radius, uint mat_min, uint mat_max,
        std::vector<g_collision_header *> &colls);
    // FindStaticCollsInLocality's parts (PS2 names and parameters, their names ours): a volume that isn't a face and a
    // cell's volumes, min and max the bounds around pos, which neither reads
    void LocalityInNonface(g_volume_triface *vol, const S_vector &pos, const S_vector &min, const S_vector &max,
        float radius, std::vector<g_collision_header *> &colls);
    void LocalityInTreeLevel(tCollTreeLevel *cell, const S_vector &pos, const S_vector &min, const S_vector &max,
        float radius, uint mat_min, uint mat_max, std::vector<g_collision_header *> &colls);
    // The moving objects a line from from along dir hits, but those with one of flags, into colls (PS2 name; the
    // parameters' names are ours), and their number; the AI's entities call it
    uint FindDynamicCollsInLine(const S_vector &from, const S_vector &dir, std::vector<g_collision_header *> &colls,
        uint flags);
    // Loads a mission's collision tree (missions\<mission>\tree.klz, "kolize"), and with dyn the moving objects'
    // grid over it (the parameters' names are ours; PS2's returns nothing either)
    void LoadCollision(const char *name, bool dyn);
    // A box moved from one matrix to the other (PS2 names and parameters, their names ours): nonzero where it hits the
    // level or a moving object. TestDBox is the wrapper of _TestDBox, PS2's g_colls.cpp's as the other wrappers.
    bool TestDBox(const I3D_bbox &bbox, const S_matrix &m0, const S_matrix &m1, const S_vector &dir,
        const S_vector &v1, const S_vector &v2, uint flags, uint flags2);
    bool _TestDBox(const I3D_bbox &bbox, const S_matrix &m0, const S_matrix &m1, const S_vector &dir,
        const S_vector &v1, const S_vector &v2, uint flags, uint flags2);
    // _TestDBox's tests of the moving objects, a cell's volumes and a volume that isn't a face (PS2 names)
    bool BoxInDynamic(tCBoxParam &p);
    bool BoxInTreeLevel(tCollTreeLevel *cell, tCBoxParam &p);
    bool BoxInNonFace(g_volume_triface *vol, tCBoxParam &p);
    // A line from from along dir against the moving objects' collisions but those whose flags have a bit of flags
    // (DYNCOLLF_*; PS2 name, PS2's takes one more uint): the object hit, NULL for none, its place into pos and the
    // normal into normal
    tDynamicCollObject *TestLineHDynamic(const S_vector &from, const S_vector &dir, S_vector *pos, S_vector *normal,
        uint flags);
    // The objects the next test leaves out, and the callback it asks (PS2 names; PS2's callback takes the object and the
    // sphere test's tCSphereParam, gcCallback)
    void DynSetNextCollOwnerMult(tDynamicCollObject **objs, uint num, gcCallback callback);
    void DynSetNextCollOwner(tDynamicCollObject *obj, gcCallback callback);
    // A line from from along dir against the collisions of a vehicle a human is in (PS2 name): the collision hit, as
    // TestLineV's
    int TestLineInVehicle(std::vector<tDynamicCollObject *> *colls, const S_vector &from, const S_vector &dir,
        S_vector *pos, S_vector *normal, uint flags);
    // The line tests' parts (PS2 names, the parameters' names ours), each true where it put a hit nearer than p's into
    // p: the moving objects, the same for _TestLineVInnerDyn, an axis-aligned box and one from inside, a volume that
    // isn't a face, a cell's volumes and a vehicle's collisions
    bool LineInDynamics(tCLineParam &p);
    bool LineInDynamicsInnerDyn(tCLineParam &p);
    bool LineInAABox(const S_vector &min, const S_vector &max, tCLineParam &p);
    bool LineInAABoxInverted(const S_vector &min, const S_vector &max, tCLineParam &p);
    bool LineInNonface(g_volume_triface *vol, tCLineParam &p);
    bool LineInTreeLevel(tCollTreeLevel *cell, tCLineParam &p);
    bool LineInVehicle(std::vector<tDynamicCollObject *> *colls, tCLineParam &p);
    // The human's spheres moved (PS2 names): against the level and the moving objects, or against the collisions of a
    // vehicle the human is in (the truck's, the rail vehicle's wagon's); nonzero for a hit
    int TestPanak2(tgcPanak2 *p);
    int TestPanak2InVehicle(std::vector<tDynamicCollObject *> *colls, tgcPanak2 *p);
    // A sphere moved against the collisions of a vehicle, as _TestSphereB against the level (PS2 name; the
    // parameters' names are ours)
    int TestSphereInVehicle(std::vector<tDynamicCollObject *> *colls, const S_vector &from, const S_vector &dir,
        float radius, S_vector *pos, S_vector *normal, uint flags, uint flags2);
    // The sphere tests' parts (PS2 names, the parameters' names ours), each true where it put a hit nearer than p's into
    // p: the moving objects, an edge (which puts the code of an end the touched point lies past into vertex and fails, for
    // the caller to test that end as a point), a face, an axis-aligned box, a volume that isn't a face, a cell's volumes
    // and a vehicle's collisions
    bool SphereInDynamics(tCSphereParam &p);
    bool SphereInEdge(const S_vector &v0, const S_vector &v1, tCSphereParam &p, uint &vertex, uint vertex0,
        uint vertex1);
    bool SphereInFace(g_volume_triface *vol, tCSphereParam &p, int &unused);
    bool SphereInAABox(const S_vector &min, const S_vector &max, tCSphereParam &p);
    bool SphereInNonface(g_volume_triface *vol, tCSphereParam &p);
    bool SphereInTreeLevel(tCollTreeLevel *cell, tCSphereParam &p);
    bool SphereInVehicle(std::vector<tDynamicCollObject *> *colls, tCSphereParam &p);
    // A point of a curve the racing's cars drive along (PS2 g_collision::gcol_CurveSphereStruct, 0x10 bytes; g_c_glob.h)
    struct gcol_CurveSphereStruct;
    // When two curves of spheres first meet (PS2 names; the parameters' names are ours): C_racing's, from
    // TestSphereSphere on each pair of their segments in time order; FLT_MAX for never, or where either curve has fewer
    // than two points
    float TestCurveCurve(const std::vector<gcol_CurveSphereStruct> *c0, float r0,
        const std::vector<gcol_CurveSphereStruct> *c1, float r1);
    // A sphere moved against a curve of spheres: the earliest time they meet, 1000 for none (PC only, the name is
    // ours; C_railway::PreduceMovement's, its copy among C_railway.cpp's functions)
    float TestSphereCurve(const S_vector &pos, const S_vector &dir, float r0,
        const std::vector<gcol_CurveSphereStruct> *curve, float r1);
    // When two spheres of radius r0 and r1, at p0 and p1 and moving by d0 and d1, first touch (PS2 name; the
    // parameters' names are ours): 0 where they already do, -1 where they never come closer, the discriminant (below
    // 0) where they miss, else the earlier root of the quadratic. Inline: the cars' and the rail vehicles'
    // IsPossibleColl inline their first calls (PS2 all of them); the copy the linker kept is C_car.obj's
    // FUNCTION: GAME 0x429c60
    float TestSphereSphere(const S_vector &p0, const S_vector &d0, float r0, const S_vector &p1, const S_vector &d1,
        float r1)
    {
        S_vector dp = p1 - p0;
        S_vector dv = d1 - d0;
        float R = r0 + r1;
        if (dp.Dot(dp) <= R * R)
            return 0.0f;
        float a = dv.Dot(dv);
        if (a <= 0.0f)
            return -1.0f;
        float b = 2.0f * dv.Dot(dp);
        float c = dp.Dot(dp) - R * R;
        float disc = b * b - 4.0f * a * c;
        if (disc < 0.0f)
            return disc;
        float s = (float)sqrt(disc);
        float inv = 1.0f / (2.0f * a);
        float t1 = (-b + s) * inv;
        float t2 = (-b - s) * inv;
        if (t1 < t2)
            return t1;
        return t2;
    }
    // A sphere slid along what it hits, up to ten passes of _TestSphereB, each plane it slid along kept in contacts
    // (PC only, the names are ours): TestSphereSlide is the wrapper of _TestSphereSlide, without flags, and returns
    // the contacts
    int TestSphereSlide(const S_vector &from, const S_vector &dir, float radius, S_slide_contact **contacts,
        uint *num);
    int _TestSphereSlide(const S_vector &from, const S_vector &dir, float radius, S_vector *pos, S_vector *normal,
        uint flags, uint flags2);
    // Puts a moving object into the collisions (PS2 name)
    void DynInsert(tDynamicCollObject *obj);
    // Takes a moving object out of the collisions (PS2 name)
    void DynErase(tDynamicCollObject *obj);
    // A moving object's collision moved: its cell found again by its sphere's position (PS2 name)
    void DynUpdate(tDynamicCollObject *obj);
    // Takes a moving object out of a vector of them (PS2 name; the parameters' names are ours)
    void DynGetOut(tDynamicCollObject *obj, std::vector<tDynamicCollObject *> *colls);
    // Puts a moving object into a vector of them (PS2 name; the parameters' names are ours)
    void DynGetIn(tDynamicCollObject *obj, std::vector<tDynamicCollObject *> *colls);
    // The moving objects' collisions optimized each frame, which C_game::Tick calls (PS2 name)
    void DynOptimizeTick();
    // PS2 name (PS2's takes a bool)
    void GameDone();
    // PS2 names, GameDone's: the moving objects' collisions out, and the level's freed (PS2's DeleteCollsLevel takes a
    // bool, the PC's nothing)
    void DynWipeOut();
    void DeleteCollsLevel();

private:
    // 0x0, the sliding sphere test's contacts (_TestSphereSlide, which TestSphereSlide returns), and their number
    // (0x280)
    S_slide_contact contacts[20];
    uint num_contacts;
    tCollisionLevel *level;             // 0x284 (PS2 0x3e4; the name is ours)
    uint level_size;                    // 0x288, the bytes LoadCollision read into it (the name is ours)
    S_dyn_grid *dyn_grid;               // 0x28c (PS2 0x3ec; the names are ours, as the next two's)
    // 0x290, the cells taken out of the grid once empty (PS2 0x3f0, its gif::vector<tDynamicPolicko *, 8>)
    std::vector<tDynamicPolicko *> free_cells;
    // 0x2a0, the cells to check, which DynOptimizeTick empties (PS2 0x3fc)
    std::vector<tDynamicPolicko *> dyn_queue;
    // 0x2b0, what DynSetNextCollOwner and DynSetNextCollOwnerMult set (the names are ours, after them): the callback,
    // the one object (0x2b4) that DynSetNextCollOwner points the list at, the list (0x2b8) and its count (0x2bc)
    gcCallback next_coll_callback;
    tDynamicCollObject *next_coll_owner;
    tDynamicCollObject **next_coll_owners;
    uint num_next_coll_owners;
    // 0x2c0, set while the sphere tests push the scattered objects they hit (SphereInDynamics passes a hit
    // ACTOR_SCATTER object to C_scatter::LineHit): TestPanak2's legs' sphere (the name is ours)
    bool push_scatter;
    // 0x2c4 (PS2 0x41c), the human whose step C_human::MovementIntern tests ahead of him with TestLineV, NULL
    // otherwise (the name is ours)
    C_actor *step_actor;
    uchar unknown_2c8[8];               // 0x2c8, no code references it
    // 0x2d0, the place of TestSphereInVehicle's last hit, an S_vector (bytes, as S_slide_contact's), which
    // nothing reads (the name is ours)
    uchar vehicle_hit_pos[0xc];
    // 0x2dc, the cell the last test tested, its column (0x2e0) and row (0x2e4), which _TestLineV, _TestLineVInnerDyn and
    // a sphere test set as they go and nothing reads (the names are ours)
    tCollTreeLevel *last_cell;
    int last_x, last_z;
    uchar unknown_2e8[8];               // 0x2e8, no code references it; the class's end

public:
    // Accessors for the code outside the class (the names are ours): inline at every call, no copy of them is left
    void SetStepActor(C_actor *value)
    {
        step_actor = value;
    }
};

// The implicit destructor (the two vectors'), which the initializer's atexit helper jumps to, after the initializer
// SYNTHETIC: GAME 0x5c2880
// ??1g_collision@@QAE@XZ

extern g_collision gifCollision;

// How far along its move the last sphere test hit (PS2 name; _TestSphereB and TestSphereInVehicle set it), below 0
// where the sphere started inside what it hit
extern float lastSphereDistance;
