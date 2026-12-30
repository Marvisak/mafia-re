#pragma once

#include "ls3df.h"

#include <d3d8types.h>

// The engine's math types (PS2 file I3d_math.cpp). LS3DF exports their out-of-line members one by one, __stdcall
// (QAG/QBG in the decorated names): a dllexport on the struct would export the inline members too.
#define I3D_MATH_API __declspec(dllexport)

#define PI 3.1415927f

struct S_matrix;
struct S_quat;

struct S_vector2 {
    float x, y;
    S_vector2();
    S_vector2(float x, float y);
#ifdef LS3DF_ENGINE // in the class, before Dot, as the lit object file's copies come (marked by name at the end)
    float Magnitude() const { return (float)sqrt(x * x + y * y); }
#endif // Dot: the lit object file's copy; the game's is the base blocks' file's
    // FUNCTION: LS3DF 0x100268e0
    // FUNCTION: LS3DF11 0x10026380
    // FUNCTION: GAME 0x4032f0
    float Dot(const S_vector2 &v) const
    {
        return x * v.x + y * v.y;
    }
#ifndef LS3DF_ENGINE // the game's Square in the class, the engine's behind the zero vector (the files' $Es)
    // FUNCTION: GAME 0x51ac60
    float Square() const
    {
        return x * x + y * y;
    }
    float Magnitude() const;
#else
    float Square() const;
#endif
    S_vector2 operator+(const S_vector2 &v) const;
    S_vector2 operator-(const S_vector2 &v) const;
    // Member by member (the game's HUD)
    S_vector2 operator*(const S_vector2 &v) const;
    S_vector2 operator*(float f) const;
    S_vector2 operator/(float f) const;
    // The game's (C_shvestky::TestOverRed)
    S_vector2 &operator+=(const S_vector2 &v);
    // The game's (C_irenka::ZapichameSi): written out, the scaled vector stays a candidate of the FPU stack past its
    // last use there
    S_vector2 &operator*=(float f);
    // Where the line through p1 along d1 meets the line through p2 along d2, false (the vector unchanged) for parallel
    // lines (the name is ours): the game's road code's, defined inline in game/ai/road_web.h
    bool Intersection(const S_vector2 &p1, const S_vector2 &d1, const S_vector2 &p2, const S_vector2 &d2);
    // Normalized unless null (the name is a guess)
    void Normalize();
    // The distance to the line through p along dir, positive on its left (Insanity3D's name)
    float DistanceToLine(const S_vector2 &p, const S_vector2 &dir) const;
    I3D_MATH_API float __stdcall AngleTo(const S_vector2 &v) const;
};

// The members come in the order of H&D Deluxe's I3D_math.h, which the copies in the engine's and the game's objects
// follow wherever two lie in one run of a file's deferred items (operator*(float) before operator+, operator*=(float)
// before operator+=, operator-(vector) before Dot, the component product before Magnitude, Square before
// SetNormalized, Dot before GetNormal); the members H&D lacks sit next to their kind.
struct S_vector {
    float x, y, z;

    // PS2 has it out of line (__ct__8S_vectorFv)
    S_vector() {}

#if defined(GAME_S_VECTOR_CTOR_OUTOFLINE)
    S_vector(float x, float y, float z);
#else
    // The out-of-line copies of this constructor and Dot the linker kept are in camera code
    // FUNCTION: LS3DF 0x1000dd60
    // FUNCTION: LS3DF11 0x1000d900
    S_vector(float x, float y, float z) : x(x), y(y), z(z) {}
#endif

    // The game's (C_dyn_object's): Insanity3D's, component by component, its out-of-line copy after
    // C_dyn_object::BoxesOverlap
    // FUNCTION: GAME 0x417820
    bool operator==(const S_vector &v) const
    {
        return x == v.x && y == v.y && z == v.z;
    }

    // The game's too: BoxesOverlap's two tests inline it and call operator== out of line, as a call nested in an
    // inlined function is where the caller has inline calls still to come
    bool operator!=(const S_vector &v) const
    {
        return !(*this == v);
    }

    // PS2 __ml__8S_vectorCFRCf: the factor by reference, so it is read again for each component. Before operator+:
    // the collision file's out-of-line copies of the two, deferred items of the precompiled header, come in header
    // order.
    // FUNCTION: LS3DF 0x100112a0
    // FUNCTION: LS3DF11 0x10010dc0
    S_vector operator*(const float &f) const
    {
        return S_vector(x * f, y * f, z * f);
    }

#ifdef GAME_AIRPLANE_TURN
    // NextNode loads the pitch scalar first for X at 0x40ace7.
    S_vector ScaleForPitch(const float &f) const
    {
        float scale_x = f;
        return S_vector(x * scale_x, y * f, z * f);
    }
#endif

    // Insanity3D's, component by component (the game's out-of-line copy follows C_PhThing::CollisionCount)
    // FUNCTION: GAME 0x45ed00
    S_vector &operator*=(const S_vector &v)
    {
        x *= v.x;
        y *= v.y;
        z *= v.z;
        return *this;
    }

    // Insanity3D's. Through these the members are addressed from the vector, not from the struct that holds it
    // (S_quat::Make(const S_vector &, float)). The single meshes' file has the out-of-line copy, for its
    // I3D_joint::GetJointMatrix.
    // FUNCTION: LS3DF 0x10056e60
    // FUNCTION: LS3DF11 0x10053420
    // FUNCTION: GAME 0x40b9e0
    S_vector &operator*=(const float &f)
    {
        x *= f;
        y *= f;
        z *= f;
        return *this;
    }

    // The game's out-of-line copy follows C_PhThing::MoveWheel
    // FUNCTION: GAME 0x45d1f0
    S_vector operator-() const
    {
        return S_vector(-x, -y, -z);
    }

    // Insanity3D's. The reciprocal is computed into the parameter, which keeps it in a stack slot where VC6 inlines
    // it: VertexLightingProcess stores it and multiplies each component by it, as the original does. A local for it
    // kept the divisor on the FPU stack in ClipFacesPersp's tessellation step (fld 1.0; fdiv st(3)), where the
    // original consumes it (fxch st(2); fdivr [1.0]). The parameter also gives I3D_part_element::Tick's color step,
    // and changes nothing else in the DLL.
    // The game's out-of-line copy follows g_collision::LocalityInNonface
    // FUNCTION: GAME 0x5ca370
    S_vector operator/(float f) const
    {
        f = 1.0f / f;
        return S_vector(x * f, y * f, z * f);
    }

    // The game's (the AI's): Insanity3D's, the reciprocal computed into the parameter as in operator/
    // FUNCTION: GAME 0x4f9bb0
    S_vector &operator/=(float f)
    {
        f = 1.0f / f;
        x *= f;
        y *= f;
        z *= f;
        return *this;
    }

    // PS2 __pl__8S_vectorCFRC8S_vector
    // FUNCTION: LS3DF 0x100112d0
    // FUNCTION: LS3DF11 0x10010df0
    S_vector operator+(const S_vector &v) const
    {
        return S_vector(x + v.x, y + v.y, z + v.z);
    }

    // PS2 __apl__8S_vectorFRC8S_vector
    S_vector &operator+=(const S_vector &v)
    {
        x += v.x;
        y += v.y;
        z += v.z;
        return *this;
    }

#if defined(GAME_RAILWAY_PASSENGER) || defined(GAME_S_VECTOR_NORMALIZE_WHEEL)
    // VC6 loads the old Z first at 0x485ff9 (passenger) and 0x4e6fc3 (resting wheel).
    S_vector &AddWithSavedZ(const S_vector &v)
    {
        x += v.x;
        y += v.y;
        float prev_z = z;
        z = prev_z + v.z;
        return *this;
    }
#endif

    // The out-of-line copy the linker kept is in camera code
    // FUNCTION: LS3DF 0x1000dd80
    // FUNCTION: LS3DF11 0x1000d920
    S_vector operator-(const S_vector &v) const
    {
        return S_vector(x - v.x, y - v.y, z - v.z);
    }

    S_vector &operator-=(const S_vector &v);

    // FUNCTION: GAME 0x51ad20
    void Zero()
    {
        x = 0.0f;
        y = 0.0f;
        z = 0.0f;
    }

    // Insanity3D's, component by component (the game's out-of-line copy follows C_dyn_object::CalcForces)
    // FUNCTION: GAME 0x415ab0
    S_vector operator*(const S_vector &v) const
    {
        return S_vector(x * v.x, y * v.y, z * v.z);
    }

#ifdef GAME_DYN_OBJECT_BOX
    // ContactDyn adds the X and Y products before Z at 0x41438e.
    float ContactDot(const S_vector &v) const
    {
        const float &vz = v.z;
        return x * v.x + y * v.y + z * vz;
    }

    // LineVsBox's fifth plane at 0x416b2b uses the Z and Y products first.
    float PlaneDot(const S_vector &v) const
    {
        return x * v.x + (z * v.z + y * v.y);
    }
#endif

    // PS2 has it out of line (Dot__8S_vectorCFRC8S_vector). After the binary operator-, as in H&D's header: the
    // camera file's out-of-line copies come in that order
    // FUNCTION: LS3DF 0x1000ddb0
    // FUNCTION: LS3DF11 0x1000d950
    float Dot(const S_vector &v) const
    {
        return x * v.x + y * v.y + z * v.z;
    }

#ifdef GAME_S_VECTOR_DOT_ODOMETER
    // Saving X first makes VC6 load velocity X before wheel X at 0x4e0c09.
    float DotOdometer(const S_vector &v) const
    {
        float dx = x;
        return dx * v.x + y * v.y + z * v.z;
    }
#endif

    // The out-of-line copy the linker kept is in collision code
    // FUNCTION: LS3DF 0x10012500
    // FUNCTION: LS3DF11 0x10012020
    float Magnitude2() const
    {
        return x * x + y * y + z * z;
    }

    // PS2 Magnitude__8S_vectorCFv. The sum is written out: a nested Square() call would take inline budget of its
    // own, which S_quat::Make(const S_matrix &) doesn't have where the original inlines the whole computation.
    // FUNCTION: LS3DF 0x1002f9f0
    // FUNCTION: LS3DF11 0x1002ecf0
    float Magnitude() const
    {
        float sq = x * x + y * y + z * z;
        if (IsMrgZeroLess(sq))
            return 0.0f;
        if (fabs(sq - 1.0f) < MRG_ZERO)
            return 1.0f;
        return (float)sqrt(sq);
    }

#ifdef GAME_S_VECTOR_AI_DISTANCE
    // FindEndCheckpoint adds the Z, X and Y squares in this order at 0x4fb98e.
    float Magnitude2ZXY() const
    {
        float sq = z * z;
        sq += x * x;
        sq += y * y;
        return sq;
    }

    // Reverse steering (0x43c674) and the police speed test (0x53acba) both add X last.
    float MagnitudeGroupedYZX() const
    {
        float sq = (y * y + z * z) + x * x;
        if (IsMrgZeroLess(sq))
            return 0.0f;
        if (fabs(sq - 1.0f) < MRG_ZERO)
            return 1.0f;
        return (float)sqrt(sq);
    }
#endif

#ifdef GAME_S_VECTOR_LENGTH_XZY
    // The truck bounds test at 0x42eb6b adds X and Z first.
    float Magnitude2XZY() const
    {
        float sq = x * x + z * z;
        sq += y * y;
        return sq;
    }

    // The same order for the selected radius and the two segments of AI_fly (0x40b1d8, 0x40b2aa).
    __forceinline float MagnitudeXZY() const
    {
        float sq = x * x + z * z;
        sq += y * y;
        if (IsMrgZeroLess(sq))
            return 0.0f;
        if (fabs(sq - 1.0f) < MRG_ZERO)
            return 1.0f;
        return (float)sqrt(sq);
    }
#endif

#ifdef GAME_S_VECTOR_FACE_LENGTH
    // The first four box faces add X, Z and Y separately before testing the closest hit.
    float FaceDistanceSq() const
    {
        float sq = x * x;
        sq += z * z;
        sq += y * y;
        return sq;
    }
#endif

    // PS2 Normalize__8S_vectorFv. A null vector becomes the unit vector along its first non-zero axis. The sum is
    // written out, as in Magnitude.
    // __forceinline: the original inlines it where a plain inline function of any spelling gets too little budget:
    // nested in GetDir and GetWorldDir (the light's constructor, I3D_target::UpdateFrames, the mirror's
    // TestVisibility and ProcessMirror, the game's C_ShotSkeleton::TestCollision; a one-statement body fits
    // there, three don't, and the body written out in GetDir and GetWorldDir changes the light's constructor and
    // UpdateV) and S_quat::Make(const S_matrix &)'s second call. Forced, its body still charges the budget but adds
    // no source of its own. The linker kept no copy of it, while it kept one of every other inline of the
    // vector.
    __forceinline void Normalize()
    {
        float sq = x * x + y * y + z * z;
        if (fabs(sq - 1.0f) < MRG_ZERO)
            return;
        if (sq < MRG_ZERO) {
            if (x != 0.0f)
                x = x < 0.0f ? -1.0f : 1.0f;
            else if (z != 0.0f)
                z = z < 0.0f ? -1.0f : 1.0f;
            else
                y = y < 0.0f ? -1.0f : 1.0f;
            return;
        }
        sq = 1.0f / (float)sqrt(sq);
        x *= sq;
        y *= sq;
        z *= sq;
    }

#ifdef GAME_S_VECTOR_NORMALIZE_WHEEL
    // At 0x4e8621 the steering axis is squared component by component in X, Y, Z order.
    __forceinline void NormalizeWheelAxis()
    {
        float sq = x * x;
        sq += y * y;
        sq += z * z;
        if (fabs(sq - 1.0f) < MRG_ZERO)
            return;
        if (sq < MRG_ZERO) {
            if (x != 0.0f)
                x = x < 0.0f ? -1.0f : 1.0f;
            else if (z != 0.0f)
                z = z < 0.0f ? -1.0f : 1.0f;
            else
                y = y < 0.0f ? -1.0f : 1.0f;
            return;
        }
        sq = 1.0f / (float)sqrt(sq);
        x *= sq;
        y *= sq;
        // VC6 shares this store with both signs of the small-Z case at 0x4e874f.
        const float factor_z = sq;
        z *= factor_z;
    }
#endif

#ifdef GAME_S_VECTOR_NORMALIZE_XY_FIRST
    // CollisionCount accumulates the squares of X and Y before Z.
    __forceinline void NormalizeXYFirst()
    {
        float xy = x * x + y * y;
        float sq = xy + z * z;
        if (fabs(sq - 1.0f) < MRG_ZERO)
            return;
        if (sq < MRG_ZERO) {
            if (x != 0.0f)
                x = x < 0.0f ? -1.0f : 1.0f;
            else if (z != 0.0f)
                z = z < 0.0f ? -1.0f : 1.0f;
            else
                y = y < 0.0f ? -1.0f : 1.0f;
            return;
        }
        sq = 1.0f / (float)sqrt(sq);
        x *= sq;
        y *= sq;
        z *= sq;
    }
#endif

#ifdef GAME_RAILWAY_PASSENGER
    // VC6 duplicates the reciprocal for X at 0x490c72 and retains it for Y and Z.
    __forceinline void NormalizeTrainHit()
    {
        float sq = x * x + y * y + z * z;
        if (fabs(sq - 1.0f) < MRG_ZERO)
            return;
        if (sq < MRG_ZERO) {
            if (x != 0.0f)
                x = x < 0.0f ? -1.0f : 1.0f;
            else if (z != 0.0f)
                z = z < 0.0f ? -1.0f : 1.0f;
            else
                y = y < 0.0f ? -1.0f : 1.0f;
            return;
        }
        sq = 1.0f / (float)sqrt(sq);
        const float factor = sq;
        x *= factor;
        y *= sq;
        z *= sq;
    }

    // Store Z on each normalization path in trafficAI (0x484b51, 0x484c76).
    __forceinline void NormalizePassenger()
    {
        float sq = x * x + y * y + z * z;
        if (fabs(sq - 1.0f) < MRG_ZERO)
            return;
        if (sq < MRG_ZERO) {
            if (x != 0.0f)
                x = x < 0.0f ? -1.0f : 1.0f;
            else if (z != 0.0f)
                z = z < 0.0f ? -1.0f : 1.0f;
            else
                y = y < 0.0f ? -1.0f : 1.0f;
            return;
        }
        sq = 1.0f / (float)sqrt(sq);
        x *= sq;
        y *= sq;
        // The reference keeps the final multiply on the x87 stack. A named scale preserves VC6's
        // initializer numbers in C_railway.cpp.
        const double scale = sq;
        const double &factor_z = scale;
        z *= factor_z;
    }
#endif

#ifdef GAME_S_VECTOR_LOADED_UP
    // LoadVehicleState starts the overturned model's squared length with Z and X
    // at 0x4cfcc1. Saving Z keeps VC6's three component loads in Z, Y, X order.
    __forceinline void NormalizeLoadedUp()
    {
        float vz = z;
        float sq = vz * vz + x * x + y * y;
        if (fabs(sq - 1.0f) < MRG_ZERO)
            return;
        if (sq < MRG_ZERO) {
            if (x != 0.0f)
                x = x < 0.0f ? -1.0f : 1.0f;
            else if (z != 0.0f)
                z = z < 0.0f ? -1.0f : 1.0f;
            else
                y = y < 0.0f ? -1.0f : 1.0f;
            return;
        }
        sq = 1.0f / (float)sqrt(sq);
        x *= sq;
        y *= sq;
        z *= sq;
    }
#endif

#ifdef GAME_S_VECTOR_NORMALIZE_TANGENT
    float Magnitude2YZX() const
    {
        float sq = (y * y + z * z) + x * x;
        return sq;
    }

    // BodyCollision adds the Y and Z squares before X in both tangent normalizations.
    // Reusing sq makes VC6 reload the rounded reciprocal for Y and Z at 0x4ea5e5.
    __forceinline void NormalizeTangent()
    {
        float sq = (y * y + z * z) + x * x;
        if (fabs(sq - 1.0f) < MRG_ZERO)
            return;
        if (sq < MRG_ZERO) {
            if (x != 0.0f)
                x = x < 0.0f ? -1.0f : 1.0f;
            else if (z != 0.0f)
                z = z < 0.0f ? -1.0f : 1.0f;
            else
                y = y < 0.0f ? -1.0f : 1.0f;
            return;
        }
        sq = 1.0f / (float)sqrt(sq);
        x *= sq;
        y *= sq;
        z *= sq;
    }
#endif

#ifdef GAME_S_VECTOR_NORMALIZE_STRIP
    // UpdateStrips squares X, then Z, then Y on the right. Binding the first product by reference
    // lets VC6 keep it on the FPU while it copies the direction back to the first endpoint.
    __forceinline void NormalizeStripXZY()
    {
        const double &xx = x * x;
        float sq = xx + z * z;
        sq += y * y;
        if (fabs(sq - 1.0f) < MRG_ZERO)
            return;
        if (sq < MRG_ZERO) {
            if (x != 0.0f)
                x = x < 0.0f ? -1.0f : 1.0f;
            else if (z != 0.0f)
                z = z < 0.0f ? -1.0f : 1.0f;
            else
                y = y < 0.0f ? -1.0f : 1.0f;
            return;
        }
        sq = 1.0f / (float)sqrt(sq);
        x *= sq;
        y *= sq;
        z *= sq;
    }
#endif

#ifdef GAME_S_VECTOR_NORMALIZE_CORNER
    // Slaif (0x4d36dc) and Move (0x4e4777) accumulate Z, Y, X. Keep the reciprocal in sq.
    __forceinline void NormalizeStepwiseZYX()
    {
        float sq = z * z;
        sq += y * y;
        sq += x * x;
        if (fabs(sq - 1.0f) < MRG_ZERO)
            return;
        if (sq < MRG_ZERO) {
            if (x != 0.0f)
                x = x < 0.0f ? -1.0f : 1.0f;
            else if (z != 0.0f)
                z = z < 0.0f ? -1.0f : 1.0f;
            else
                y = y < 0.0f ? -1.0f : 1.0f;
            return;
        }
        sq = 1.0f / (float)sqrt(sq);
        x *= sq;
        y *= sq;
        z *= sq;
    }

    // Slaif sums Y, Z, X separately and keeps the reciprocal through all three products (0x4d39c3).
    __forceinline void NormalizeCorner()
    {
        float sq = y * y;
        sq += z * z;
        sq += x * x;
        if (fabs(sq - 1.0f) < MRG_ZERO)
            return;
        if (sq < MRG_ZERO) {
            if (x != 0.0f)
                x = x < 0.0f ? -1.0f : 1.0f;
            else if (z != 0.0f)
                z = z < 0.0f ? -1.0f : 1.0f;
            else
                y = y < 0.0f ? -1.0f : 1.0f;
            return;
        }
        double factor = 1.0f / (float)sqrt(sq);
        x *= factor;
        y *= factor;
        z *= factor;
    }
#endif

#ifdef GAME_S_VECTOR_ROW_LENGTH
    // S_RailSeats::Init at 0x482e84 accumulates Z and X before adding Y.
    // Using the same expression for both lets VC6 reuse the squared length.
    float MagnitudeZXY() const
    {
        float sq = z * z + x * x;
        sq += y * y;
        if (IsMrgZeroLess(sq))
            return 0.0f;
        if (fabs(sq - 1.0f) < MRG_ZERO)
            return 1.0f;
        return (float)sqrt(sq);
    }

    __forceinline void NormalizeZXY()
    {
        float sq = z * z + x * x;
        sq += y * y;
        if (fabs(sq - 1.0f) < MRG_ZERO)
            return;
        if (sq < MRG_ZERO) {
            if (x != 0.0f)
                x = x < 0.0f ? -1.0f : 1.0f;
            else if (z != 0.0f)
                z = z < 0.0f ? -1.0f : 1.0f;
            else
                y = y < 0.0f ? -1.0f : 1.0f;
            return;
        }
        sq = 1.0f / (float)sqrt(sq);
        x *= sq;
        y *= sq;
        z *= sq;
    }

#ifdef GAME_S_VECTOR_CAMERA_HEADING
    // G_Camera::Tick rounds the reciprocal before scaling X (0x5eec7f).
    // Saving X and scaling Y first makes VC6 reload that factor for all three products.
    __forceinline void NormalizeSavedZXY()
    {
        float sq = z * z + x * x;
        sq += y * y;
        if (fabs(sq - 1.0f) < MRG_ZERO)
            return;
        if (sq < MRG_ZERO) {
            if (x != 0.0f)
                x = x < 0.0f ? -1.0f : 1.0f;
            else if (z != 0.0f)
                z = z < 0.0f ? -1.0f : 1.0f;
            else
                y = y < 0.0f ? -1.0f : 1.0f;
            return;
        }
        float vx = x;
        const float reciprocal = 1.0f / (float)sqrt(sq);
        const float &factor = reciprocal;
        y *= factor;
        x = vx * factor;
        z *= factor;
    }
#endif
#endif

#ifdef GAME_WAGON_WHEEL_ROTATION
    float DotZXY(const S_vector &v) const
    {
        float sq = z * v.z;
        sq += x * v.x;
        sq += y * v.y;
        return sq;
    }
#endif

#ifdef GAME_S_VECTOR_COLLISION_ZYX
    // IsPossibleColl starts with the Z component at 0x44c711.
    float Magnitude2ZYX() const
    {
        float sq = z * z;
        sq += y * y;
        sq += x * x;
        return sq;
    }

    __forceinline void NormalizeZYX()
    {
        float sq = z * z;
        sq += y * y;
        sq += x * x;
        if (fabs(sq - 1.0f) < MRG_ZERO)
            return;
        if (sq < MRG_ZERO) {
            if (x != 0.0f)
                x = x < 0.0f ? -1.0f : 1.0f;
            else if (z != 0.0f)
                z = z < 0.0f ? -1.0f : 1.0f;
            else
                y = y < 0.0f ? -1.0f : 1.0f;
            return;
        }
        // VC6 keeps the reciprocal on the x87 stack while scaling X, then Y and Z.
        double factor = 1.0f / (float)sqrt(sq);
        x = factor * x;
        y = factor * y;
        z = factor * z;
    }
#endif

#ifdef GAME_S_VECTOR_NORMALIZE_SAVED_XYZ
    // At the last node GetPathNode loads Z, Y, X and accumulates the squared length in X, Y, Z order
    // (0x4f9665). Keep the component reads separate so VC6 preserves both orders on the x87 stack.
    __forceinline void NormalizeSavedXYZ()
    {
        float dz = z;
        float dy = y;
        float dx = x;
        float sq = dx * dx;
        sq += dy * dy;
        sq += dz * dz;
        if (fabs(sq - 1.0f) < MRG_ZERO)
            return;
        if (sq < MRG_ZERO) {
            if (x != 0.0f)
                x = x < 0.0f ? -1.0f : 1.0f;
            else if (z != 0.0f)
                z = z < 0.0f ? -1.0f : 1.0f;
            else
                y = y < 0.0f ? -1.0f : 1.0f;
            return;
        }
        sq = 1.0f / (float)sqrt(sq);
        x *= sq;
        y *= sq;
        z *= sq;
    }
#endif

#ifdef GAME_S_VECTOR_HEAD_PLANE
    // TestPanak2 adds the X and Z products before Y (0x5d610d). The second
    // local for point.x makes VC6 load that product first on the x87 stack.
    float DotHeadPlane(const S_vector &point) const
    {
        float nz = z;
        float point_x = point.x;
        float px = point_x;
        return px * x + nz * point.z + y * point.y;
    }
#endif

#ifdef GAME_S_VECTOR_NORMALIZE_SAVED_X
    // Save X before computing the reciprocal. VC6 keeps X on the x87 stack in
    // FillDriverCurve (0x559563) and reloads the rounded factor for the first
    // multiply in the final branch of PathCorrection (0x44087a).
    __forceinline void NormalizeWithSavedX()
    {
        float sq = x * x + y * y + z * z;
        if (fabs(sq - 1.0f) < MRG_ZERO)
            return;
        if (sq < MRG_ZERO) {
            if (x != 0.0f)
                x = x < 0.0f ? -1.0f : 1.0f;
            else if (z != 0.0f)
                z = z < 0.0f ? -1.0f : 1.0f;
            else
                y = y < 0.0f ? -1.0f : 1.0f;
            return;
        }
        double vx = x;
        float f = 1.0f / (float)sqrt(sq);
        x = vx * f;
        y *= f;
        z *= f;
    }
#endif

#ifdef GAME_S_VECTOR_NORMALIZE_SEPARATE_FACTOR
    // Hit and isInConnection keep the reciprocal in a separate local. VC6 then
    // uses the original x87 evaluation order without changing GetOptimalPath.
    __forceinline void NormalizeWithFactor()
    {
        float sq = x * x + y * y + z * z;
        if (fabs(sq - 1.0f) < MRG_ZERO)
            return;
        if (sq < MRG_ZERO) {
            if (x != 0.0f)
                x = x < 0.0f ? -1.0f : 1.0f;
            else if (z != 0.0f)
                z = z < 0.0f ? -1.0f : 1.0f;
            else
                y = y < 0.0f ? -1.0f : 1.0f;
            return;
        }
        float f = 1.0f / (float)sqrt(sq);
        x *= f;
        y *= f;
        z *= f;
    }
#endif

#ifdef GAME_S_VECTOR_MAGNITUDE_STEPWISE
    // The same body with the sum forced in three statements, in the order S_rail_human::MoveTo's expansion of
    // Magnitude has (original 0x4835be-0x4835e0): y2 (0x2c), then x2 (0x28), then z2 (0x30). The single expression
    // above lets VC6 emit (y2 + z2) + x2 there, and enumerating x first swaps the first two squares. Addition is
    // commutative, so only the instruction order changes. Declared only for the translation unit that defines the
    // switch (C_railway.cpp): a member every translation unit sees would re-time their inlining.
    __forceinline float MagnitudeStepwise() const
    {
        float sq = y * y;
        sq += x * x;
        sq += z * z;
        if (IsMrgZeroLess(sq))
            return 0.0f;
        if (fabs(sq - 1.0f) < MRG_ZERO)
            return 1.0f;
        return (float)sqrt(sq);
    }

    // GameInit inlines this sum when choosing a traffic generator (0x48c067).
    // Forcing the other Z, Y, X lengths inline would change FillCurve and PreduceMovement.
    __forceinline float MagnitudeStepwiseZYX() const
    {
        float sq = z * z;
        sq += y * y;
        sq += x * x;
        if (IsMrgZeroLess(sq))
            return 0.0f;
        if (fabs(sq - 1.0f) < MRG_ZERO)
            return 1.0f;
        return (float)sqrt(sq);
    }

    // GetSafeSpeed loads the first segment in X, Y, Z order at 0x49155b.
    __forceinline float MagnitudeXYZ() const
    {
        float sq = x * x;
        sq += y * y;
        sq += z * z;
        if (IsMrgZeroLess(sq))
            return 0.0f;
        if (fabs(sq - 1.0f) < MRG_ZERO)
            return 1.0f;
        return (float)sqrt(sq);
    }

    // FillCurve and PreduceMovement square the components in Z, Y, X order (0x48e53a and 0x48f02d).
    float MagnitudeZYX() const
    {
        float sq = z * z;
        sq += y * y;
        sq += x * x;
        if (IsMrgZeroLess(sq))
            return 0.0f;
        if (fabs(sq - 1.0f) < MRG_ZERO)
            return 1.0f;
        return (float)sqrt(sq);
    }

    // PredvidaciKolize starts the length of the first segment with Y at 0x441c04.
    float MagnitudeYZX() const
    {
        float sq = y * y;
        sq += z * z;
        sq += x * x;
        if (IsMrgZeroLess(sq))
            return 0.0f;
        if (fabs(sq - 1.0f) < MRG_ZERO)
            return 1.0f;
        return (float)sqrt(sq);
    }

    // PredvidaciKolize compares the hit distance after adding the squares in X, Z, Y order (0x441827).
    __forceinline float MagnitudeStepwiseXZY() const
    {
        float sq = x * x;
        sq += z * z;
        sq += y * y;
        if (IsMrgZeroLess(sq))
            return 0.0f;
        if (fabs(sq - 1.0f) < MRG_ZERO)
            return 1.0f;
        return (float)sqrt(sq);
    }
#endif

#ifdef GAME_S_VECTOR_NORMALIZE_STEPWISE
    // The same body with the sum forced left to right as three statements, in the order S_rail_human::MoveTo's
    // inlined I3D_frame::GetDir has (original 0x4836c4-0x4836ec): x2 (0x14), then y2 (0x18), then z2 (0x1c). The
    // single expression above lets VC6 emit (y2 + z2) + x2 there. Declared only for the translation unit that
    // defines the switch (C_railway.cpp): a member every translation unit sees would re-time their inlining.
    __forceinline void NormalizeStepwise()
    {
        float sq = x * x;
        sq += y * y;
        sq += z * z;
        if (fabs(sq - 1.0f) < MRG_ZERO)
            return;
        if (sq < MRG_ZERO) {
            if (x != 0.0f)
                x = x < 0.0f ? -1.0f : 1.0f;
            else if (z != 0.0f)
                z = z < 0.0f ? -1.0f : 1.0f;
            else
                y = y < 0.0f ? -1.0f : 1.0f;
            return;
        }
        float f = 1.0f / (float)sqrt(sq);
        x *= f;
        y *= f;
        z *= f;
    }
#endif

#ifdef GAME_S_VECTOR_NORMALIZE_YZX
    // The same body with the sum written as (y2 + z2) + x2: g_collision::_TestDBox's first site (original
    // 0x5c49b2) squares z, then y, then x, while the single expression above lets VC6 emit (x2 + y2) + z2. The
    // single expression y*y + z*z, not three `sq +=` statements, is what makes VC6 load the operands in that
    // order. Declared only for the translation unit that defines the switch (g_c_glob.cpp): a member every
    // translation unit sees would re-time their inlining. attempt/mafia-re cycle 1528 measured the same device at
    // 97.27 -> 98.21 object and 97.08 -> 98.02 linked for this function.
    __forceinline void NormalizeStepwiseYZX()
    {
#ifdef GAME_S_VECTOR_TRAFFIC_HEADING
        // Traffic AI sums Y, Z, X for the squared lengths ending at 0x4afd05, 0x4b0045 and 0x4b0c60.
        float sq = y * y;
        sq += z * z;
#else
        float sq = y * y + z * z;
#endif
        sq += x * x;
        if (fabs(sq - 1.0f) < MRG_ZERO)
            return;
        if (sq < MRG_ZERO) {
            if (x != 0.0f)
                x = x < 0.0f ? -1.0f : 1.0f;
            else if (z != 0.0f)
                z = z < 0.0f ? -1.0f : 1.0f;
            else
                y = y < 0.0f ? -1.0f : 1.0f;
            return;
        }
        float f = 1.0f / (float)sqrt(sq);
        x *= f;
        y *= f;
#ifdef GAME_S_VECTOR_TRAFFIC_HEADING
        // Keep the reciprocal on the x87 stack for the final camera-axis multiply (0x4afdfc).
        const double scale = f;
        const double &scale_z = scale;
        z *= scale_z;
#else
        z *= f;
#endif
    }
#endif

    // Sets the vector to v normalized (3.76's name). The out-of-line copy the linker kept is in collision code.
    // The sum is written out, as in Magnitude: through Dot, the math's callers leave that call out of line. The
    // reciprocal goes into sq, one variable: as two, the inlined copies' locals weigh less and take other frame slots
    // (I3D_shadow::UpdateShadowBox's).
    // FUNCTION: LS3DF 0x10014970
    // FUNCTION: LS3DF11 0x10014490
    void SetNormalized(const S_vector &v)
    {
        x = v.x;
        y = v.y;
        z = v.z;
        float sq = v.x * v.x + v.y * v.y + v.z * v.z;
        if (fabs(sq - 1.0f) < MRG_ZERO) {
            x = v.x;
            y = v.y;
            z = v.z;
            return;
        }
        if (sq < MRG_ZERO) {
            if (v.x != 0.0f)
                x = v.x < 0.0f ? -1.0f : 1.0f;
            else if (v.z != 0.0f)
                z = v.z < 0.0f ? -1.0f : 1.0f;
            else
                y = v.y < 0.0f ? -1.0f : 1.0f;
            return;
        }
        sq = 1.0f / (float)sqrt(sq);
        x = v.x * sq;
        y = v.y * sq;
        z = v.z * sq;
    }

    // PS2 has it out of line (Cross__8S_vectorCFRC8S_vector). I3d_math.cpp's copy comes where the original's
    // does, after SetRot
    // FUNCTION: LS3DF 0x1002e360
    // FUNCTION: LS3DF11 0x1002d660
    S_vector Cross(const S_vector &v) const
    {
        return S_vector(y * v.z - z * v.y, z * v.x - x * v.z, x * v.y - y * v.x);
    }

#ifdef GAME_S_VECTOR_CROSS_SAVED_Y
    // MoveCount at 0x45e109 loads the up vector's Y before the forward vector's X for the last product.
    S_vector CrossSavedY(const S_vector &v) const
    {
        float dy = y;
        return S_vector(y * v.z - z * v.y, z * v.x - x * v.z, x * v.y - dy * v.x);
    }
#endif

    // Insanity3D's
    float Sum() const
    {
        return x + y + z;
    }

    // Whether the vector is null, its square below MRG_ZERO's (the game's C_shvestky::TestOverRed; the name is a
    // guess)
    bool IsNull() const;
    // Insanity3D's (the game's: defined in VE_BreakageGlass.cpp, its only user)
    float DistanceToPlane(const S_vector &p, const S_vector &n) const;
    // The signed distance to the plane (the game's: the wheels' MoveWheel)
    float DistanceToPlane(const struct S_plane &pl) const;
    // Insanity3D's: the distance from the line through p along dir, -1e16 where dir is null (the game's
    // g_collision::LineInDynamics and LineInDynamicsInnerDyn)
    float DistanceToLine(const S_vector &p, const S_vector &dir) const
    {
        float len_2 = dir.Magnitude2();
        if (len_2 < MRG_ZERO)
            return -1e+16f;
        float u = dir.Dot(*this - p) / len_2;
        return (p + dir * u - *this).Magnitude();
    }

    // The normal of the triangle u1, v1, w1: (w1 - v1) x (u1 - v1), not normalized (PS2
    // GetNormal__8S_vectorFRC8S_vectorRC8S_vectorRC8S_vector; Insanity3D has the same arithmetic with six floats). The
    // differences are vectors: the copy the linker kept in camera code keeps one in a frame of its own, and where the
    // camera inlines it late, the two operator- calls stay out of line.
    // FUNCTION: LS3DF 0x1000ddd0
    // FUNCTION: LS3DF11 0x1000d970
    void GetNormal(const S_vector &u1, const S_vector &v1, const S_vector &w1)
    {
        S_vector u = w1 - v1, v = u1 - v1;
        x = u.y * v.z - u.z * v.y;
        y = u.z * v.x - u.x * v.z;
        z = u.x * v.y - u.y * v.x;
    }

    // GetNormal's normal from the differences scaled up, normalized (the name is a guess): the lit object's faces,
    // defined in I3d_lit_object.cpp
    void GetUnitNormal(const S_vector &u1, const S_vector &v1, const S_vector &w1);
    I3D_MATH_API float __stdcall CosAngleTo(const S_vector &v) const;
    I3D_MATH_API float __stdcall AngleTo(const S_vector &v) const;
    I3D_MATH_API S_vector &__stdcall operator*=(const S_matrix &m);
    I3D_MATH_API S_vector __stdcall operator*(const S_matrix &m) const;
    I3D_MATH_API S_vector __stdcall RotateByMatrix(const S_matrix &m) const;
    I3D_MATH_API S_vector __stdcall RotateByNormMatrix(const S_matrix &m) const;
};

// A 4x4 matrix whose rows are the axes and the position (row vectors: v * m)
// On D3DMATRIX (m[4][4] is its), as D3DX's D3DXMATRIX: with a base class the matrix is no POD, so VC6 constructs a
// returned matrix where it goes (DrawCircle2D, SetWorldDir use it in place, where it copies a POD first), while
// assignment stays its own block copy, which it schedules with the code around (UpdateWMatrixProc), and a static
// matrix needs no guard (DrawSphere). A constructor would give both of the latter.
struct S_matrix : D3DMATRIX {

    // A row as a vector (PS2 __cl__8S_matrixFi)
    S_vector &operator()(int i)
    {
        return *(S_vector *)m[i];
    }

    const S_vector &operator()(int i) const
    {
        return *(const S_vector *)m[i];
    }

    // An element (Insanity3D's S_matrix has the same pair). Its address is computed from the matrix, where a row's
    // member goes through the row's address: m(1, 1) is [m + 0x14], m(1).y is [row + 4].
    // FUNCTION: GAME 0x47a3b0
    float &operator()(int r, int c)
    {
        return m[r][c];
    }

    const float &operator()(int r, int c) const
    {
        return m[r][c];
    }

    I3D_MATH_API void __stdcall Identity();
    I3D_MATH_API S_matrix __stdcall RotateByMatrix(const S_matrix &mat) const;
    I3D_MATH_API bool __stdcall Inverse(const S_matrix &mat);
    // this = a * b without the last column (affine matrices)
    S_matrix &Make(const S_matrix &m1, const S_matrix &m2);
    I3D_MATH_API S_matrix &__stdcall operator*=(const S_matrix &mat);
    I3D_MATH_API S_matrix __stdcall operator*(const S_matrix &mat) const;
    I3D_MATH_API S_matrix __stdcall Mult4X4(const S_matrix &mat) const;
    // PS2 has it in S_matrix4 (Make4X4__9S_matrix4FRC9S_matrix4RC9S_matrix4)
    S_matrix &Make4X4(const S_matrix &m1, const S_matrix &m2);
    I3D_MATH_API void __stdcall SetDir(const S_vector &dir);
    I3D_MATH_API void __stdcall SetDir3(const S_vector &dir, const S_vector &up);
    I3D_MATH_API void __stdcall SetDir(const S_vector &dir, const S_vector &up);
    I3D_MATH_API void __stdcall SetRot3(const S_quat &q);
    I3D_MATH_API void __stdcall SetRot(const S_quat &q);
    I3D_MATH_API void __stdcall SetRot(const S_matrix &mat);
    I3D_MATH_API S_vector __stdcall GetScale() const;
    I3D_MATH_API S_vector __stdcall GetScale2() const;
    I3D_MATH_API float __stdcall GetUScale() const;

    // The game's (defined after the zero vector). Zero is Insanity3D's name; Invert (ours) inverts the matrix in
    // place, __stdcall as the exported members: the game's copy takes the matrix on the stack.
    void Zero();
    bool __stdcall Invert();
    // The inverse (H&D Deluxe's operator): the lit object's rectangle search, defined in I3d_lit_object.cpp
    S_matrix operator~() const;
};

// A rotation: s is the cosine of half the angle, v the axis scaled by its sine (PS2 __ct__6S_quatFfRC8S_vector). PS2's
// layout has the axis first, the PC's s.
struct S_quat {
    float s;
    S_vector v;

    S_quat() {}

    S_quat(float s, const S_vector &v) : s(s), v(v) {}

    // PS2 __ct__6S_quatFffff
    S_quat(float s, float x, float y, float z) : s(s)
    {
        v.x = x;
        v.y = y;
        v.z = z;
    }

    // Insanity3D's name, s first as there. The axis as a chain (the constructors store z, y, x); Zero() is three
    // statements. Through the inline function the pose's constructor sets its zero register where the original does,
    // the statements written out set it at the start; the frame's constructor compiles the same either way.
    void Identity()
    {
        s = 1.0f;
        v.x = v.y = v.z = 0.0f;
    }

    // Out of line after S_quat::Make(const S_matrix &), its only caller that doesn't inline it
    // FUNCTION: LS3DF 0x1002fa70
    // FUNCTION: LS3DF11 0x1002ed70
    S_quat operator*(const S_quat &q) const
    {
        return S_quat(s * q.s - v.Dot(q.v), q.v * s + v * q.s + v.Cross(q.v));
    }

#ifdef GAME_AIRPLANE_TURN
    S_quat ApplyPitch(const S_quat &q) const
    {
        return S_quat(s * q.s - v.Dot(q.v), q.v * s + v.ScaleForPitch(q.s) + v.Cross(q.v));
    }
#endif

    I3D_MATH_API S_matrix __stdcall RotationMatrix() const;
    I3D_MATH_API S_vector __stdcall GetDir() const;
    I3D_MATH_API void __stdcall Make(const S_vector &axis, float angle);
    I3D_MATH_API void __stdcall Make(const S_matrix &m);
    I3D_MATH_API void __stdcall SetDir(const S_vector &dir, float roll);
    I3D_MATH_API void __stdcall Inverse(S_vector &axis, float &angle) const;
    I3D_MATH_API S_quat __stdcall Slerp(const S_quat &q, float t, bool shorten) const;
    I3D_MATH_API S_quat __stdcall RotateByMatrix(const S_matrix &m) const;
    I3D_MATH_API void __stdcall Normalize();

    // The game's (defined after the zero vector; the names are ours)
    S_quat operator+(const S_quat &q) const;
    S_quat operator-(const S_quat &q) const;
    S_quat &operator*=(const S_quat &q);
#ifdef GAME_WAGON_WHEEL_ROTATION
    S_quat &MultiplyZXY(const S_quat &q);
#endif
    S_quat operator*(float f) const;
    // q by value
    float Dot(S_quat q) const;
};

struct S_plane {
    S_vector normal;
    float d;

    // Insanity3D's constructors and ComputePlane (the three-point one H&D's): the plane through three points, which the
    // area's UpdateV builds for each face. Defined after the zero vector, as inline code before it moves the $Es.
    S_plane() {}
    S_plane(const S_vector &n, float d1);
    S_plane(const S_vector &v0, const S_vector &v1, const S_vector &v2);
    void ComputePlane(const S_vector &v0, const S_vector &v1, const S_vector &v2);
    __forceinline void NormalizeNormal();

    I3D_MATH_API bool __stdcall IntersectionLine(const S_plane &pl, S_vector &xpt, S_vector &xdir) const;
    // The game's: the plane from its normal's components and d, and the plane moved by a matrix (Insanity3D's
    // operator*: the normal rotated, d from a point of the plane moved), which the wheels' MoveWheel inlines
    S_plane(float x, float y, float z, float d1);
    S_plane operator*(const S_matrix &m) const;
    // Where a line meets the plane (Insanity3D's name; the game's, defined in VE_BreakageGlass.cpp)
    bool Intersection(const S_vector &pos, const S_vector &dir, S_vector &ret) const;
};

// The vectors' empty constructor, out of line for the vector constructor iterator (the scene's weather particles and
// regions): the scene file's copy, folded with S_plane's (our PDB keeps either name, S_plane's until I3d_area.cpp,
// from clipping.cpp's CheckClipFaces to I3d_pose.cpp, from I3d_singlemesh.cpp to I3d_occluder.cpp and in
// I3d_particle.cpp, the lit object file's VERTEX_STRUCT's since I3d_lit_object.cpp)
// FUNCTION: LS3DF 0x1004e960
// ??0S_plane@@QAE@XZ

// FUNCTION: LS3DF11 0x1004c7f0
// ??0S_plane@@QAE@XZ

LS3D_EXPORT float __cdecl RandFloat();
I3D_MATH_API S_matrix __stdcall RotateXMatrix(float angle);
I3D_MATH_API S_matrix __stdcall RotateYMatrix(float angle);
I3D_MATH_API S_matrix __stdcall RotateZMatrix(float angle);
I3D_MATH_API bool __stdcall LineLineIntersect(const S_vector &p1, const S_vector &dir1, const S_vector &p2,
    const S_vector &dir2, float &t1, float &t2);

// An axis-aligned box (PS2 I3D_bbox)
struct I3D_bbox {
    S_vector min;
    S_vector max;

    I3D_bbox() {}

    // In the body: windows.h's min and max macros would take an initializer list's min(...)
    I3D_bbox(const S_vector &a, const S_vector &b)
    {
        min = a;
        max = b;
    }

    // Insanity3D's name
    bool IsValid() const { return min.x <= max.x; }

    // An empty box (PS2 name)
    void Invalidate()
    {
        min.x = min.y = min.z = 1e16f;
        max.x = max.y = max.z = -1e16f;
    }

    // Grows the box to hold the point (PS2 Absorb__8I3D_bboxFRC8S_vector). The out-of-line copy the linker kept is in
    // collision code.
    // FUNCTION: LS3DF 0x10014dd0
    // FUNCTION: LS3DF11 0x100148f0
    void Absorb(const S_vector &v)
    {
        if (min.x > v.x)
            min.x = v.x;
        if (max.x < v.x)
            max.x = v.x;
        if (min.y > v.y)
            min.y = v.y;
        if (max.y < v.y)
            max.y = v.y;
        if (min.z > v.z)
            min.z = v.z;
        if (max.z < v.z)
            max.z = v.z;
    }
};

// A triangle's vertex indices (PS2 I3D_triface). Here, not with the meshes' types: the clipper's arrays (clipper.cpp,
// which includes only this header) hold them.
struct I3D_triface {
    ushort vi[3];

    ushort &operator[](int i)
    {
        return vi[i];
    }

    const ushort &operator[](int i) const
    {
        return vi[i];
    }
};

// Every engine file that includes the header gets its own (PS2 name). Its $E isn't where it is defined: the files
// are compiled with /YX (see tools/autopch.py). Besides its $E, the collision tests, the occluder's, the
// projector's and the shadows' visual's constructors and render.cpp's mirrors read it. PS2's files also construct
// a ZeroSQuat; the PC's construct only the vector. Every file's copy is annotated at the end of this header. The
// game's files have none: the original's initializer table has no $E for it in them.
#ifdef LS3DF_ENGINE
static S_vector ZeroSVector(0.0f, 0.0f, 0.0f);
#endif

// Whether |f| is below MRG_ZERO, compared as integers through a pushed temporary (ls3df.h has the game's copy). The
// engine's is defined behind the zero vector: its body in front moves the interpolator's and the math file's $Es.
#ifdef LS3DF_ENGINE
#pragma warning(push)
#pragma warning(disable: 4035)
inline bool IsAbsMrgZero(float f)
{
    __asm {
        fld f
        push eax
        fabs
        fstp dword ptr [esp]
        pop edx
        xor eax, eax
        cmp edx, MRG_ZERO_BITMASK
        setl al
    }
}
#pragma warning(pop)
#endif

#ifdef LS3DF_ENGINE // the engine's S_vector2::Square, behind the zero vector (the game's is in the class)
inline float S_vector2::Square() const { return x * x + y * y; }
#endif
// PS2 has a copy in every file that uses it (a local IdentityMatrix in .data, after the zero vector); here constant
// data, the D3DMATRIX (an S_matrix has no initializer list). Every object of the original that includes the header
// has a copy, first in its .rdata (58), though only 12 read theirs: VC6 emits one only where the source references it,
// uncalled inline functions included, so the engine has an accessor nobody calls, I3DGetIdentityMatrix (Insanity3D's
// name), after the zero vector (before it, it moved the files' $Es). Game.exe has 5 copies, where its code reads one.
static const D3DMATRIX IdentityMatrixData = {
    1.0f, 0.0f, 0.0f, 0.0f,
    0.0f, 1.0f, 0.0f, 0.0f,
    0.0f, 0.0f, 1.0f, 0.0f,
    0.0f, 0.0f, 0.0f, 1.0f,
};
#define IdentityMatrix (*(const S_matrix *)&IdentityMatrixData)
#ifdef LS3DF_ENGINE
inline const S_matrix &I3DGetIdentityMatrix() { return IdentityMatrix; }
#endif

// The lit objects' (Construct). Defined after the zero vector, as inline code before it moves the files' $Es (see
// ZeroSVector). Magnitude too, though the lit object file's copy comes before Dot's and the $E: in the class, with
// Square out of it, it gets there, but the game's copies want operator- before it, as H&D Deluxe's class has. The
// order is H&D's (the game's copies: operator*(float) before operator+=, the component product before operator+).
inline S_vector2::S_vector2() {}

inline S_vector2::S_vector2(float x1, float y1) : x(x1), y(y1) {}

inline S_vector2 S_vector2::operator*(float f) const
{
    return S_vector2(x * f, y * f);
}

inline S_vector2 S_vector2::operator*(const S_vector2 &v) const
{
    return S_vector2(x * v.x, y * v.y);
}

inline S_vector2 &S_vector2::operator*=(float f)
{
    x *= f;
    y *= f;
    return *this;
}

inline S_vector2 S_vector2::operator/(float f) const
{
    f = 1.0f / f;
    return S_vector2(x * f, y * f);
}

inline S_vector2 S_vector2::operator+(const S_vector2 &v) const
{
    return S_vector2(x + v.x, y + v.y);
}

inline S_vector2 &S_vector2::operator+=(const S_vector2 &v)
{
    x += v.x;
    y += v.y;
    return *this;
}

inline S_vector2 S_vector2::operator-(const S_vector2 &v) const
{
    return S_vector2(x - v.x, y - v.y);
}

#ifndef LS3DF_ENGINE // the game's (the engine's is in the class)

// FUNCTION: GAME 0x402550
inline float S_vector2::Magnitude() const
{
    return (float)sqrt(x * x + y * y);
}
#endif
inline void S_vector2::Normalize()
{
    float len = Magnitude();
    // Divides: C_cache_base_block::IsBlockInRange's copy (0x402f90) keeps the reciprocal for y's multiply only so,
    // and PS2 divides too (two div.s). The engine's code doesn't call it.
    if (len > MRG_ZERO) {
        x /= len;
        y /= len;
    }
}

// The base blocks' file's copy (game/mission/m_cache.cpp)
// FUNCTION: GAME 0x402570
inline float S_vector2::DistanceToLine(const S_vector2 &p, const S_vector2 &dir) const
{
    S_vector2 n(-dir.y, dir.x);
    n.Normalize();
    return Dot(n) - p.Dot(n);
}

inline bool S_vector::IsNull() const
{
    return x * x + y * y + z * z < 1e-16f;
}

// The vector scaled, both by value (the engine's sector sound blend and the game; PS2 has no copy: its compiler
// inlines it); __fastcall under /Gr, so the result's address comes in ecx. Game.exe's out-of-line copy is in the
// check builder's file (the name is a guess; the first caller is C_racing's, 0x54d7b0)
// FUNCTION: GAME 0x4f8430
inline S_vector operator*(float f, S_vector v)
{
    return S_vector(v.x * f, v.y * f, v.z * f);
}

// The game's S_matrix and S_quat functions (Game.exe has their out-of-line copies; LS3DF none), after the zero
// vector as S_vector2's. Their bodies move the /YX deferred items of twelve of LS3DF's files (ten of 1.1's),
// no code; at I3D.h's end they would move three (two).

// A loop: memset gives the same code (rep stosd), but swaps three reloads in 1.1's I3D_lit_object::Construct,
// which the number of symbols declared before it decides
// FUNCTION: GAME 0x47a3d0
inline void S_matrix::Zero()
{
    for (int i = 0; i < 16; i++)
        ((float *)m)[i] = 0.0f;
}

// FUNCTION: GAME 0x47a440
inline bool __stdcall S_matrix::Invert()
{
    return Inverse(S_matrix(*this));
}

// FUNCTION: GAME 0x47a4b0
inline S_quat S_quat::operator+(const S_quat &q) const
{
    return S_quat(s + q.s, v + q.v);
}

// The game's copy adds the axes too: only s is subtracted
// FUNCTION: GAME 0x47a500
inline S_quat S_quat::operator-(const S_quat &q) const
{
    return S_quat(s - q.s, v + q.v);
}

// FUNCTION: GAME 0x47a550
inline S_quat &S_quat::operator*=(const S_quat &q)
{
    float s1 = s;
    s = s * q.s - v.Dot(q.v);
    v = q.v * s1 + v * q.s + v.Cross(q.v);
    return *this;
}

#ifdef GAME_WAGON_WHEEL_ROTATION
inline S_quat &S_quat::MultiplyZXY(const S_quat &q)
{
    float s1 = s;
    s = s * q.s - v.DotZXY(q.v);
    v = q.v * s1 + v * q.s + v.Cross(q.v);
    return *this;
}
#endif

// FUNCTION: GAME 0x47a640
inline S_quat S_quat::operator*(float f) const
{
    return S_quat(s * f, v * f);
}

// FUNCTION: GAME 0x47a690
inline float S_quat::Dot(S_quat q) const
{
    return v.Dot(q.v) + s * q.s;
}

// Insanity3D's. Defined after the zero vector, as inline code before it moves the files' $Es (see ZeroSVector): the
// portals' ParsePortal copies a vertex and subtracts the next in place, its z left dead.
// FUNCTION: GAME 0x4564a0
inline S_vector &S_vector::operator-=(const S_vector &v)
{
    x -= v.x;
    y -= v.y;
    z -= v.z;
    return *this;
}

// Insanity3D's: the occluders' UpdateShadow assigns its plane along the view through a temporary of it
inline S_plane::S_plane(const S_vector &n, float d1) : normal(n), d(d1) {}

inline S_plane::S_plane(float x, float y, float z, float d1) : normal(x, y, z), d(d1) {}

inline S_plane S_plane::operator*(const S_matrix &m) const
{
    S_vector n = normal.RotateByMatrix(m);
    return S_plane(n, -((-normal * d) * m).Dot(n));
}

inline float S_vector::DistanceToPlane(const S_plane &pl) const
{
    return Dot(pl.normal) + pl.d;
}

// H&D Deluxe's, the three calls written out (Insanity3D's calls ComputePlane, which m_PrepareDummyStruct's plane
// temporaries then call out of line); PS2 inlines these three calls wherever a plane is built from three points.
inline S_plane::S_plane(const S_vector &v0, const S_vector &v1, const S_vector &v2)
{
    normal.GetNormal(v0, v1, v2);
    NormalizeNormal();
    d = -normal.Dot(v0);
}

// The normal, normalized, then d: Insanity3D's and H&D Deluxe's order (both normalize through S_vector::Normalize,
// which the plane can't, see NormalizeNormal). The game has an out-of-line copy (C_recorder.h)
inline void S_plane::ComputePlane(const S_vector &v0, const S_vector &v1, const S_vector &v2)
{
    normal.GetNormal(v0, v1, v2);
    NormalizeNormal();
    d = -normal.Dot(v0);
}

// The plane's own normalization, not S_vector::Normalize: where a null normal gets its unit vector, the planes built from
// three points (the area's and occluder's UpdateV, the occluder's UpdateShadow, UpdatePortal) store x's and y's -1 or 1
// as integer constants, which these if/else statements give; Normalize's ternaries store y through the FPU, as vectors
// normalized directly need (S_quat::Inverse, the light's UpdateV). __forceinline: plain inline, UpdatePortal leaves it
// out of line; written out in ComputePlane it takes the budget that inlines GetNormal there, and ComputePlane forced
// inlines too much in UpdateShadow. The reciprocal goes into sq, as in SetNormalized: a local of its own keeps the slot
// the plane's Dot then takes for the point's x (CullThruPortal's first plane). (The name is a guess: nothing names it.)
__forceinline void S_plane::NormalizeNormal()
{
#ifdef GAME_PLANE_NORMAL_XZY
    // C_seagull::GameInit computes the wall normal's horizontal length first (0x59ea93).
    float sq = (normal.x * normal.x + normal.z * normal.z) + normal.y * normal.y;
#else
    float sq = normal.x * normal.x + normal.y * normal.y + normal.z * normal.z;
#endif
    if (fabs(sq - 1.0f) < MRG_ZERO)
        return;
    if (sq < MRG_ZERO) {
        if (normal.x != 0.0f) {
            if (normal.x < 0.0f)
                normal.x = -1.0f;
            else
                normal.x = 1.0f;
        } else if (normal.z != 0.0f) {
            if (normal.z < 0.0f)
                normal.z = -1.0f;
            else
                normal.z = 1.0f;
        } else {
            if (normal.y < 0.0f)
                normal.y = -1.0f;
            else
                normal.y = 1.0f;
        }
        return;
    }
    sq = 1.0f / (float)sqrt(sq);
    normal.x *= sq;
    normal.y *= sq;
    normal.z *= sq;
}

// Globals.cpp (PS2 names)
extern I3D_bbox UnitBBox;
extern S_vector UnitVector;
extern S_vector ZeroVector;

// The box's eight corners, in a buffer of its own
S_vector *BBoxVertices(const I3D_bbox &bbox);

// The guard of BBoxVertices' static buffer, and the function its first call registers with atexit (it has nothing
// to destroy). VC6 numbers both per file, after the zero vector's three numbers, so the names hold only while no
// other file has them. Other files have a $E13 too: reccmp pairs the annotations of a name with our functions of that
// name in address order, so this one holds with every earlier file's annotated (I3d_scene.h).
// GLOBAL: LS3DF 0x101c5290
// GLOBAL: LS3DF11 0x101c2390
// S12
// SYNTHETIC: LS3DF 0x1006bc90
// SYNTHETIC: LS3DF11 0x10068d20
// $E13

// More of Globals.cpp's $Es, annotated for later files' of the same names: the destructor StaticInstance's thunk
// registers, UnitBBox's initializer and ZeroVector's
// SYNTHETIC: LS3DF 0x1006b660
// SYNTHETIC: LS3DF11 0x100686f0
// $E5

// SYNTHETIC: LS3DF 0x1006bb80
// SYNTHETIC: LS3DF11 0x10068c10
// $E10

// SYNTHETIC: LS3DF 0x1006bcc0
// SYNTHETIC: LS3DF11 0x10068d50
// $E20

// The smaller and the larger of two values, through references (PS2 Min<T>, which the sort lists' Sort calls): the
// clamps of S_vector::AngleTo and the sectors' SetSoundData take the addresses of their bounds. After the zero vector,
// with the other inline code that mustn't move the files' $Es.
template<class T>
inline const T &Min(const T &a, const T &b)
{
    return a < b ? a : b;
}

template<class T>
inline const T &Max(const T &a, const T &b)
{
    return a > b ? a : b;
}

// Every file's ZeroSVector and IdentityMatrixData in the original, in link order. reccmp pairs globals of one name
// with ours in address order (without a warning), so all of them are annotated: one left out would give each file
// after it the next file's. The files' $Es pair through the vectors too: reccmp matches the .CRT$XCU entries by the
// matched globals they write.

// clipper.cpp
// GLOBAL: LS3DF 0x100aef6c
// GLOBAL: LS3DF11 0x100ac08c
// ZeroSVector
// GLOBAL: LS3DF 0x1009b2c0
// GLOBAL: LS3DF11 0x100982c0
// IdentityMatrixData

// clipping.cpp
// GLOBAL: LS3DF 0x100af7cc
// GLOBAL: LS3DF11 0x100ac8ec
// ZeroSVector
// GLOBAL: LS3DF 0x1009b320
// GLOBAL: LS3DF11 0x10098320
// IdentityMatrixData

// clipping2.cpp
// GLOBAL: LS3DF 0x100af7d8
// GLOBAL: LS3DF11 0x100ac8f8
// ZeroSVector
// GLOBAL: LS3DF 0x1009b360
// GLOBAL: LS3DF11 0x10098360
// IdentityMatrixData

// I3d_animation.cpp
// GLOBAL: LS3DF 0x100af7e4
// GLOBAL: LS3DF11 0x100ac904
// ZeroSVector
// GLOBAL: LS3DF 0x1009b3a0
// GLOBAL: LS3DF11 0x100983a0
// IdentityMatrixData

// I3d_area.cpp
// GLOBAL: LS3DF 0x100af7f0
// GLOBAL: LS3DF11 0x100ac910
// ZeroSVector
// GLOBAL: LS3DF 0x1009b420
// GLOBAL: LS3DF11 0x10098420
// IdentityMatrixData

// I3d_billboard.cpp
// GLOBAL: LS3DF 0x100af800
// GLOBAL: LS3DF11 0x100ac920
// ZeroSVector
// GLOBAL: LS3DF 0x1009b4d0
// GLOBAL: LS3DF11 0x100984d0
// IdentityMatrixData

// I3d_camera.cpp
// GLOBAL: LS3DF 0x100af80c
// GLOBAL: LS3DF11 0x100ac92c
// ZeroSVector
// GLOBAL: LS3DF 0x1009b690
// GLOBAL: LS3DF11 0x10098690
// IdentityMatrixData

// i3d_collision.cpp
// GLOBAL: LS3DF 0x100af838
// GLOBAL: LS3DF11 0x100ac958
// ZeroSVector
// GLOBAL: LS3DF 0x1009b778
// GLOBAL: LS3DF11 0x10098778
// IdentityMatrixData

// I3d_driver.cpp
// GLOBAL: LS3DF 0x100afbac
// GLOBAL: LS3DF11 0x100acccc
// ZeroSVector
// GLOBAL: LS3DF 0x1009b7f0
// GLOBAL: LS3DF11 0x100987f0
// IdentityMatrixData

// I3d_dummy.cpp
// GLOBAL: LS3DF 0x100c0010
// GLOBAL: LS3DF11 0x100bd130
// ZeroSVector
// GLOBAL: LS3DF 0x1009b8e0
// GLOBAL: LS3DF11 0x100988e0
// IdentityMatrixData

// I3d_frame.cpp
// GLOBAL: LS3DF 0x100c001c
// GLOBAL: LS3DF11 0x100bd13c
// ZeroSVector
// GLOBAL: LS3DF 0x1009b978
// GLOBAL: LS3DF11 0x10098978
// IdentityMatrixData

// I3d_interpolator.cpp
// GLOBAL: LS3DF 0x100c004c
// GLOBAL: LS3DF11 0x100bd16c
// ZeroSVector
// GLOBAL: LS3DF 0x1009ba18
// GLOBAL: LS3DF11 0x10098a18
// IdentityMatrixData

// I3d_joint.cpp
// GLOBAL: LS3DF 0x100c0058
// GLOBAL: LS3DF11 0x100bd178
// ZeroSVector
// GLOBAL: LS3DF 0x1009ba68
// GLOBAL: LS3DF11 0x10098a68
// IdentityMatrixData

// I3d_landscape.cpp
// GLOBAL: LS3DF 0x100c0068
// GLOBAL: LS3DF11 0x100bd188
// ZeroSVector
// GLOBAL: LS3DF 0x1009baf8
// GLOBAL: LS3DF11 0x10098af8
// IdentityMatrixData

// I3d_light.cpp
// GLOBAL: LS3DF 0x101b42ec
// GLOBAL: LS3DF11 0x101b140c
// ZeroSVector
// GLOBAL: LS3DF 0x1009bc40
// GLOBAL: LS3DF11 0x10098c40
// IdentityMatrixData

// I3d_lit_object.cpp: GetInvMatrix and GetGeoMatrix use the matrix in world space
// GLOBAL: LS3DF 0x101b4308
// GLOBAL: LS3DF11 0x101b1428
// ZeroSVector
// GLOBAL: LS3DF 0x1009bcf8
// GLOBAL: LS3DF11 0x10098cf8
// IdentityMatrixData

// I3d_material.cpp
// GLOBAL: LS3DF 0x101b4318
// GLOBAL: LS3DF11 0x101b1438
// ZeroSVector
// GLOBAL: LS3DF 0x1009be60
// GLOBAL: LS3DF11 0x10098e60
// IdentityMatrixData

// I3d_math.cpp
// GLOBAL: LS3DF 0x101b4324
// GLOBAL: LS3DF11 0x101b1444
// ZeroSVector
// GLOBAL: LS3DF 0x1009bf48
// GLOBAL: LS3DF11 0x10098f48
// IdentityMatrixData

// I3d_mesh.cpp
// GLOBAL: LS3DF 0x101b4330
// GLOBAL: LS3DF11 0x101b1450
// ZeroSVector
// GLOBAL: LS3DF 0x1009bfa0
// GLOBAL: LS3DF11 0x10098fa0
// IdentityMatrixData

// I3d_mirror.cpp
// GLOBAL: LS3DF 0x101b434c
// GLOBAL: LS3DF11 0x101b146c
// ZeroSVector
// GLOBAL: LS3DF 0x1009c050
// GLOBAL: LS3DF11 0x10099050
// IdentityMatrixData

// I3d_model.cpp
// GLOBAL: LS3DF 0x101b435c
// GLOBAL: LS3DF11 0x101b147c
// ZeroSVector
// GLOBAL: LS3DF 0x1009c120
// GLOBAL: LS3DF11 0x10099120
// IdentityMatrixData

// I3d_morph.cpp
// GLOBAL: LS3DF 0x101b4398
// GLOBAL: LS3DF11 0x101b14b8
// ZeroSVector
// GLOBAL: LS3DF 0x1009c218
// GLOBAL: LS3DF11 0x10099218
// IdentityMatrixData

// I3d_object.cpp
// GLOBAL: LS3DF 0x101b43a4
// GLOBAL: LS3DF11 0x101b14c4
// ZeroSVector
// GLOBAL: LS3DF 0x1009c2f8
// GLOBAL: LS3DF11 0x100992f8
// IdentityMatrixData

// I3d_occluder.cpp: the constructor copies the vector
// GLOBAL: LS3DF 0x101b43b0
// GLOBAL: LS3DF11 0x101b14d0
// ZeroSVector
// GLOBAL: LS3DF 0x1009c3e0
// GLOBAL: LS3DF11 0x100993e0
// IdentityMatrixData

// I3d_particle.cpp: GetGeoMatrix uses the matrix in world space, the renderer as its world matrix
// GLOBAL: LS3DF 0x101b43cc
// GLOBAL: LS3DF11 0x101b14ec
// ZeroSVector
// GLOBAL: LS3DF 0x1009c478
// GLOBAL: LS3DF11 0x10099478
// IdentityMatrixData

// I3d_portal.cpp
// GLOBAL: LS3DF 0x101b43e0
// GLOBAL: LS3DF11 0x101b1500
// ZeroSVector
// GLOBAL: LS3DF 0x1009c6f8
// GLOBAL: LS3DF11 0x100996f8
// IdentityMatrixData

// I3d_pose.cpp
// GLOBAL: LS3DF 0x101b45ec
// GLOBAL: LS3DF11 0x101b170c
// ZeroSVector
// GLOBAL: LS3DF 0x1009c750
// GLOBAL: LS3DF11 0x10099750
// IdentityMatrixData

// I3d_projector.cpp: the constructor copies the vector; GetInvMatrix and GetGeoMatrix use the matrix in world
// space
// GLOBAL: LS3DF 0x101b45fc
// GLOBAL: LS3DF11 0x101b171c
// ZeroSVector
// GLOBAL: LS3DF 0x1009c7c8
// GLOBAL: LS3DF11 0x100997c8
// IdentityMatrixData

// I3d_scene.cpp: the matrix is m_RenderWeatherSystem's world matrix
// GLOBAL: LS3DF 0x101b4e3c
// GLOBAL: LS3DF11 0x101b1f5c
// ZeroSVector
// GLOBAL: LS3DF 0x1009c8b8
// GLOBAL: LS3DF11 0x100998b8
// IdentityMatrixData

// I3d_sector.cpp
// GLOBAL: LS3DF 0x101b4f1c
// GLOBAL: LS3DF11 0x101b203c
// ZeroSVector
// GLOBAL: LS3DF 0x1009ca48
// GLOBAL: LS3DF11 0x10099a48
// IdentityMatrixData

// I3d_shadow.cpp: the visual's constructor copies the vector; GetInvMatrix and GetGeoMatrix use the matrix in
// world space
// GLOBAL: LS3DF 0x101b4f30
// GLOBAL: LS3DF11 0x101b2050
// ZeroSVector
// GLOBAL: LS3DF 0x1009cb00
// GLOBAL: LS3DF11 0x10099b00
// IdentityMatrixData

// I3d_singlemesh.cpp
// GLOBAL: LS3DF 0x101b5088
// GLOBAL: LS3DF11 0x101b21a8
// ZeroSVector
// GLOBAL: LS3DF 0x1009cc48
// GLOBAL: LS3DF11 0x10099c48
// IdentityMatrixData

// I3d_singlemorph.cpp
// GLOBAL: LS3DF 0x101b5094
// GLOBAL: LS3DF11 0x101b21b4
// ZeroSVector
// GLOBAL: LS3DF 0x1009cd40
// GLOBAL: LS3DF11 0x10099d40
// IdentityMatrixData

// I3d_sound.cpp
// GLOBAL: LS3DF 0x101b50a0
// GLOBAL: LS3DF11 0x101b21c0
// ZeroSVector
// GLOBAL: LS3DF 0x1009ce30
// GLOBAL: LS3DF11 0x10099e30
// IdentityMatrixData

// I3d_target.cpp
// GLOBAL: LS3DF 0x101b50ac
// GLOBAL: LS3DF11 0x101b21cc
// ZeroSVector
// GLOBAL: LS3DF 0x1009cf18
// GLOBAL: LS3DF11 0x10099f18
// IdentityMatrixData

// I3d_user.cpp
// GLOBAL: LS3DF 0x101b50c8
// GLOBAL: LS3DF11 0x101b21e8
// ZeroSVector
// GLOBAL: LS3DF 0x1009cfb8
// GLOBAL: LS3DF11 0x10099fb8
// IdentityMatrixData

// I3d_visual.cpp
// GLOBAL: LS3DF 0x101b50d4
// GLOBAL: LS3DF11 0x101b21f4
// ZeroSVector
// GLOBAL: LS3DF 0x1009d048
// GLOBAL: LS3DF11 0x1009a048
// IdentityMatrixData

// I3d_volume.cpp
// GLOBAL: LS3DF 0x101b50e0
// GLOBAL: LS3DF11 0x101b2200
// ZeroSVector
// GLOBAL: LS3DF 0x1009d118
// GLOBAL: LS3DF11 0x1009a118
// IdentityMatrixData

// IBManager.cpp
// GLOBAL: LS3DF 0x101b50ec
// GLOBAL: LS3DF11 0x101b220c
// ZeroSVector
// GLOBAL: LS3DF 0x1009d1b0
// GLOBAL: LS3DF11 0x1009a1b0
// IdentityMatrixData

// lightmap.cpp
// GLOBAL: LS3DF 0x101b5138
// GLOBAL: LS3DF11 0x101b2248
// ZeroSVector
// GLOBAL: LS3DF 0x1009d1f0
// GLOBAL: LS3DF11 0x1009a1f0
// IdentityMatrixData

// Load.cpp: the vector is right before LoadFramy: the 1-based reads of the frames address 4 bytes before the
// array (load4ds.cpp), which falls in it
// GLOBAL: LS3DF 0x101b5154
// GLOBAL: LS3DF11 0x101b2264
// ZeroSVector
// GLOBAL: LS3DF 0x1009d250
// GLOBAL: LS3DF11 0x1009a250
// IdentityMatrixData

// Load3ds.cpp
// GLOBAL: LS3DF 0x101c3bd8
// GLOBAL: LS3DF11 0x101c0ce8
// ZeroSVector
// GLOBAL: LS3DF 0x1009d298
// GLOBAL: LS3DF11 0x1009a298
// IdentityMatrixData

// load4ds.cpp
// GLOBAL: LS3DF 0x101c3bf0
// GLOBAL: LS3DF11 0x101c0d00
// ZeroSVector
// GLOBAL: LS3DF 0x1009d2d8
// GLOBAL: LS3DF11 0x1009a2d8
// IdentityMatrixData

// Load5ds.cpp
// GLOBAL: LS3DF 0x101c3c18
// GLOBAL: LS3DF11 0x101c0d28
// ZeroSVector
// GLOBAL: LS3DF 0x1009d318
// GLOBAL: LS3DF11 0x1009a318
// IdentityMatrixData

// Mesh.cpp
// GLOBAL: LS3DF 0x101c3c24
// GLOBAL: LS3DF11 0x101c0d34
// ZeroSVector
// GLOBAL: LS3DF 0x1009d358
// GLOBAL: LS3DF11 0x1009a358
// IdentityMatrixData

// render.cpp: the mirrors' reflections are drawn with the vector
// GLOBAL: LS3DF 0x101c4c50
// GLOBAL: LS3DF11 0x101c1d60
// ZeroSVector
// GLOBAL: LS3DF 0x1009d398
// GLOBAL: LS3DF11 0x1009a398
// IdentityMatrixData

// T&l.cpp
// GLOBAL: LS3DF 0x101c4d44
// GLOBAL: LS3DF11 0x101c1e54
// ZeroSVector
// GLOBAL: LS3DF 0x1009d3e0
// GLOBAL: LS3DF11 0x1009a3e0
// IdentityMatrixData

// VBManager.cpp
// GLOBAL: LS3DF 0x101c5008
// GLOBAL: LS3DF11 0x101c2118
// ZeroSVector
// GLOBAL: LS3DF 0x1009d430
// GLOBAL: LS3DF11 0x1009a430
// IdentityMatrixData

// Globals.cpp
// GLOBAL: LS3DF 0x101c51c0
// GLOBAL: LS3DF11 0x101c22c0
// ZeroSVector
// GLOBAL: LS3DF 0x1009d480
// GLOBAL: LS3DF11 0x1009a480
// IdentityMatrixData

// IGraph.cpp
// GLOBAL: LS3DF 0x101c5414
// GLOBAL: LS3DF11 0x101c2514
// ZeroSVector
// GLOBAL: LS3DF 0x1009d4c0
// GLOBAL: LS3DF11 0x1009a4c0
// IdentityMatrixData

// IShow.cpp
// GLOBAL: LS3DF 0x101c5c40
// GLOBAL: LS3DF11 0x101c2d40
// ZeroSVector
// GLOBAL: LS3DF 0x1009d630
// GLOBAL: LS3DF11 0x1009a630
// IdentityMatrixData

// IShowAC3.cpp
// GLOBAL: LS3DF 0x101c5dac
// GLOBAL: LS3DF11 0x101c2eac
// ZeroSVector
// GLOBAL: LS3DF 0x1009d850
// GLOBAL: LS3DF11 0x1009a850
// IdentityMatrixData

// ITexture.cpp
// GLOBAL: LS3DF 0x101c61f8
// GLOBAL: LS3DF11 0x101c32f8
// ZeroSVector
// GLOBAL: LS3DF 0x1009d890
// GLOBAL: LS3DF11 0x1009a890
// IdentityMatrixData

// IS_3Dlistener.cpp
// GLOBAL: LS3DF 0x101c62b4
// GLOBAL: LS3DF11 0x101c33b4
// ZeroSVector
// GLOBAL: LS3DF 0x1009d928
// GLOBAL: LS3DF11 0x1009a928
// IdentityMatrixData

// IS_3Dsound.cpp
// GLOBAL: LS3DF 0x101c62c4
// GLOBAL: LS3DF11 0x101c33c4
// ZeroSVector
// GLOBAL: LS3DF 0x1009d9a0
// GLOBAL: LS3DF11 0x1009a9a0
// IdentityMatrixData

// IS_driver.cpp
// GLOBAL: LS3DF 0x101c62d0
// GLOBAL: LS3DF11 0x101c33d0
// ZeroSVector
// GLOBAL: LS3DF 0x1009da48
// GLOBAL: LS3DF11 0x1009aa48
// IdentityMatrixData

// IS_sound.cpp
// GLOBAL: LS3DF 0x101c62f4
// GLOBAL: LS3DF11 0x101c33f4
// ZeroSVector
// GLOBAL: LS3DF 0x1009dac8
// GLOBAL: LS3DF11 0x1009aac8
// IdentityMatrixData

// IS_source.cpp
// GLOBAL: LS3DF 0x101c6310
// GLOBAL: LS3DF11 0x101c3410
// ZeroSVector
// GLOBAL: LS3DF 0x1009db50
// GLOBAL: LS3DF11 0x1009ab50
// IdentityMatrixData

// Globals.cpp's function statics, which VC6's PDB lists under their plain names: the buffer of the result's text
// (the driver's two str are in I3d_driver.h; globals of one name pair in address order) and BBoxVertices' vertices
// GLOBAL: LS3DF 0x101c5148
// GLOBAL: LS3DF11 0x101c2248
// str

// The two BBoxVertices' buffers, the pointer overload's first, and that one's guard
// GLOBAL: LS3DF 0x101c51d0
// GLOBAL: LS3DF11 0x101c22d0
// v

// GLOBAL: LS3DF 0x101c5230
// GLOBAL: LS3DF11 0x101c2330
// v

// GLOBAL: LS3DF 0x101c5291
// GLOBAL: LS3DF11 0x101c2391
// $S14

// S_vector2::Magnitude, in the class in the engine's view
// FUNCTION: LS3DF 0x100268c0
// FUNCTION: LS3DF11 0x10026360
// ?Magnitude@S_vector2@@QBEMXZ
