#pragma once

#include "actors/C_actor.h"
#include "collision/g_colls.h"

// An object's record of a cutscene (AddToCutscene gives 0x28 bytes for the first two types, 0x30 for the third; the
// names are ours): what PlayStep reads, where the frame was at the time
struct S_dyn_object_record
{
    int time;                           // 0x0, S_cutscene_record's
    int type;                           // 0x4
    S_vector pos;                       // 0x8, the frame's position
    S_quat rot;                         // 0x14, its rotation
    uchar unknown_24[4];                // 0x24, the record is 0x28 bytes; nothing reads or writes the last dword
};

// Where a part is (0x4c bytes, the names are ours): the position and the world matrix, which PlaceFrame gives the frame
// and ClampMatrix keeps within a thousand
struct S_dyn_pose
{
    S_vector pos;                       // 0x0
    S_matrix matrix;                    // 0xc
};

// A part of an object's body (0xc8 bytes, the names are ours; the class has three): a rigid body the step moves from one
// to the other (IntegrateStep), AI's cur_part to next_part. Its implicit constructor is the folded empty function
// 0x401c60, which the object's constructor calls for each of the three.
struct S_dyn_part
{
    S_dyn_part();
    S_dyn_pose pose;                    // 0x0
    S_vector velocity;                  // 0x4c
    S_vector rot_velocity;              // 0x58, in the world's axes
    S_vector force;                     // 0x64, CalcForces' sum
    S_vector torque;                    // 0x70
    S_matrix inv_matrix;                // 0x7c, IntegrateStep's: the products of the matrix's columns times the inverse inertia
    S_vector rot_velocity_local;        // 0xbc, rot_velocity through inv_matrix
};

// The number of parts and of the contacts' ring (the names are ours)
#define DYN_NUM_PARTS 3
#define DYN_NUM_RING 30
#define DYN_NUM_CORNERS 8
#define DYN_MAX_HITS 50
#define DYN_MAX_TOUCHING 5
// SaveData's version
#define DYN_OBJECT_DATA_VERSION 0x11
// The collision types of the dummies dynA and dynS (dynB's is DYNCOLL_OBB; the names are guesses)
#define DYNCOLL_DYNA 0x81
#define DYNCOLL_DYNS 0x82

// The objects of dynamic parts (PC only, the name is ours: its model's dummy frames named dynA, dynB and dynS give the
// collision, a part of 0xc8 bytes each from 0x130 on), 0xc9c bytes: a rigid body (a box or a sphere) AI moves in
// sub-steps with its own physics, C_PhThing's kin, and puts into the moving objects' grid. C_mission::CreateActor
// creates it for ACTOR_DYN_OBJECT.
// VTABLE: GAME 0x6234f8
class C_dyn_object : public C_actor
{
public:
    C_dyn_object();
    virtual ~C_dyn_object();
    // The vtable's other overrides (the slots' names are C_actor's); PlayRecord, GetRecordPos, GetRecordRot and
    // DuplicateFrom are the linker's folded constant functions
    virtual int RecordKey(int time);
    virtual void PlayRecord(int time);
    virtual void PlayStep(int time);
    virtual S_vector GetRecordPos(int time);
    virtual S_quat GetRecordRot(int time);
    virtual bool AddToCutscene();
    virtual void AI(uint time);
    virtual bool Init(I3D_frame *frm);
    virtual bool SaveData(C_chunk *chunk);
    virtual bool LoadData(C_chunk *chunk);
    virtual void DuplicateFrom(C_actor *act) {}
    virtual void GameInit();
    virtual void GameDone();
    virtual bool Collision(C_actor *act, const S_vector &v1, const S_vector &v2, const S_vector &v3, float f,
        I3D_frame *frm);
    virtual bool Hit(int type, const S_vector &v1, const S_vector &v2, const S_vector &v3, float f, C_actor *act,
        uint u, I3D_frame *frm);

    // The names and the parameters of the rest are ours but GetRVelMassJ's (C_PhThing's): the roles are first guesses

    // Wakes the objects the list of touching ones holds (a wake-up of one gives the next) and empties it
    void WakeTouching();
    // A force at a world point on the current part: the sums of force and torque, and the object wakes up
    void AddForce(S_vector point, S_vector force);
    // A point's place from the object's centre, its velocity, the weight and the rotation an impulse along axis
    // there makes, as C_PhThing's (0x413f30)
    void GetRVelMassJ(const S_vector &point, const S_vector &axis, S_vector *rel, S_vector *point_vel,
        float *mass, S_vector *rot_response);
    // C_railway::Collide's (0x490649), the same without the impulse's part: gives the place from the centre, the
    // velocity, the weight and the inverse matrix at the point (the name and the parameters are placeholders: rename
    // them with C_railway.cpp's call)
    void GetRVelMass(const S_vector &point, S_vector &rel, S_vector &point_vel, float &mass_out,
        S_matrix &inv_matrix_out);
    // The impulses of a contact of the part with another object's part, and the other's Collision with them
    bool ContactDyn(int part, const S_vector *normal, const S_vector *point, const S_vector *vel, C_dyn_object *other);
    // The same with an actor that has no parts
    bool ContactActor(int part, const S_vector *normal, const S_vector *point, const S_vector *vel, C_actor *other);
    // An impulse at a world point (C_PhThing's name): the velocity and the rotation take it, and the object wakes up
    void ExternalImpuls(S_vector point, S_vector impulse);
    // The forces on a part: the weight, the damping, the contacts' friction and the ones at the support points
    void CalcForces(int part);
    // The matrix's rows turned by the rotation velocity over dt (the copy of src into dst)
    void RotateMatrix(S_matrix *dst, const S_matrix *src, const S_vector *rot, float dt);
    // The matrix's rotation transposed, a zero translation
    S_matrix TransposeRot(const S_matrix &m);
    // The matrix's rows normalized, the third taken from the first two
    void Orthonormalize(S_matrix &m);
    // The step of dt from cur_part to next_part: the position, the matrix, the velocities and the inverse inertia
    void IntegrateStep(float dt);
    // A contact's response on a part: the contact's normal, its point and the velocity there
    bool ApplyContact(int part, const S_vector *normal, const S_vector *point, const S_vector *vel);
    // Puts a contact into the ring (its place, the time and the actor it is of), the ring's index
    int AddContact(const S_vector &pos, float time, C_actor *act);
    // Clears the ring's contacts of the index
    void RemoveContact(int index);
    // A line against the object's box, the first hit's place and normal
    bool LineVsBox(const S_vector &from, const S_vector &to, S_vector &hit, S_vector &normal);
    // Two oriented boxes' separating axes (the matrix of the second in the first's space, their distance, their half
    // sizes)
    int TestOBB(const S_matrix &rot, const S_vector &dist, const S_vector &half_a, const S_vector &half_b);
    // Whether the object's box and another's overlap, after the scales were taken out
    int BoxesOverlap(C_dyn_object *other);
    // The part's corners against the contacts' planes in the ring: the corners that crossed one into the global lists
    // (and the earliest time into hit_time), the ones lying against one and moving into it into hit_contact and
    // hit_pos; returns hit_state
    int FindContacts(int part);
    // The corners of FindContacts' global list again, at the part's new place: the ones moving into their plane go
    // into hit_contact and hit_pos; returns hit_state
    int ResolveContacts(int part);
    // The mass, the inertia and the damping from the frame's box and density (the density, the damping and the other
    // factors from Init)
    void InitMass();
    // The frame's place copied into the frame by a part's pose, and the rotation by its directions
    void PlaceFrame(S_dyn_pose &pose);
    // A matrix's elements within a thousand
    void ClampMatrix(S_matrix *m);
    // EnumFrames' callback of GameInit: the dummy frames named dynA, dynB and dynS (the object's box or sphere) make the
    // object's collision (the frame's matrix and inverse, the bounding box and sphere)
    static I3DENUMRET __stdcall cbEnumColl(I3D_frame *frm, uint user);

private:
    S_vector half_size;                 // 0x70, the frame's box's half extents, scaled (InitMass)
    int hit_state;                      // 0x7c, FindContacts': 0 a corner crossed a plane, 1 one moves into a plane, 2 none,
                                        // 3 one lies deep behind a plane (its way out is a global)
    int cur_part;                       // 0x80, the part AI has now (an index of parts)
    int next_part;                      // 0x84, the part IntegrateStep writes
    S_vector corners[8];                // 0x88, the box's corners in the frame's space
    C_dyn_object *touching[DYN_MAX_TOUCHING];   // 0xe8, the objects it touches, which wake up with it
    int num_touching;                   // 0xfc
    bool unknown_100;                   // 0x100, 1 from GameInit, nothing reads it
    int sleep_delay;                    // 0x104, 5 from AddForce and ExternalImpuls, AI counts it down (a guess)
    int tick;                           // 0x108, AI's (-1 .. its parity and its fourth)
    int contact_index;                  // 0x10c, the ring contact it rests on, -1 for none
    float inv_mass;                     // 0x110
    float mass;                         // 0x114
    S_vector inv_inertia;               // 0x118, per axis (InitMass)
    S_vector inertia;                   // 0x124
    S_dyn_part parts[DYN_NUM_PARTS];    // 0x130
    float linear_drag;                  // 0x388, .32 from Init
    float angular_drag;                 // 0x38c, .5 from Init
    S_vector force_sum;                 // 0x390, AddForce's
    S_vector torque_sum;                // 0x39c
    bool in_contact;                    // 0x3a8, AI sets it after a pass with contacts; AddForce and IntegrateStep clear it
    I3D_frame *last_collider_frame;     // 0x3ac, the last Collision's actor's frame (a guess; unread)
    int step_count;                     // 0x3b0, IntegrateStep's: every third clamps the matrix
    S_vector ring_pos[DYN_NUM_RING];    // 0x3b4, the contacts' ring: the places (zero for a free entry)
    float ring_time[DYN_NUM_RING];      // 0x51c
    C_actor *ring_actor[DYN_NUM_RING];  // 0x594
    int ring_start;                     // 0x60c
    int ring_count;                     // 0x610
    S_vector prev_world_corners[DYN_NUM_CORNERS];   // 0x614, the corners at the last step (AI copies them)
    S_vector world_corners[DYN_NUM_CORNERS];        // 0x674, the corners in the world now
    int hit_contact[DYN_MAX_HITS];      // 0x6d4, the ring index of each hit's plane
    S_vector hit_pos[DYN_MAX_HITS];     // 0x79c, the points
    int num_hits;                       // 0x9f4, of hit_contact and hit_pos
    float hit_time;                     // 0x9f8, the earliest fraction of the step a corner crossed a plane, -1 for none
    S_vector support_points[DYN_NUM_RING];  // 0x9fc
    int num_support_points;             // 0xb64
    bool awake;                         // 0xb68, ACTSTATE_ACTIVE (AI puts it to sleep)
    bool woke;                          // 0xb69
    uchar unknown_b6c[0x48];            // 0xb6c, no reference to it
    S_matrix matrix;                    // 0xbb4, the frame's, which the collision uses
    S_matrix inv_matrix;                // 0xbf4
    tDynamicCollObject coll;            // 0xc34, DYNCOLL_OBB (dynB), 0x81 (dynA) or 0x82 (dynS)
    I3D_frame *coll_frame;              // 0xc7c, the dummy frame cbEnumColl took
    float density;                      // 0xc80, 50 from Init, 1 where not above zero
    float friction;                     // 0xc84, .4
    float side_friction;                // 0xc88, 2.5; CalcForces' friction along a cylinder's side (a guess)
    float restitution;                  // 0xc8c, .6: an impulse takes 1 + it
    bool is_cylinder;                   // 0xc90, false from Init, nothing sets it
    float radius;                       // 0xc94, half_size's length (GameInit)
    uchar unknown_c98[4];               // 0xc98, unread; the size needs it (CreateActor's new pushes 0xc9c)
};

// SYNTHETIC: GAME 0x4189b0
// C_dyn_object::`scalar deleting destructor'
