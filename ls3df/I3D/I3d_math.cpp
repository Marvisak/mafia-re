// The math types' functions, at 0x1002cda0-0x1003055f in the original. The PS2 build names the file and has these
// functions from RandFloat to LineLineIntersect. The PC adds RotateXMatrix, S_vector2::AngleTo, Mult4X4, SetRot,
// GetScale2, CosAngleTo and S_quat::GetDir, has S_matrix::RotateByMatrix earlier, and other SetDir and SetDir3
// algorithms. Make4X4 comes right after Mult4X4, which inlines it.
// The header's zero vector (PS2 ZeroSVector) has its dynamic initializer between S_vector::RotateByMatrix and
// RotateByNormMatrix (0x1002ea90), and the copy of S_vector::Cross comes after the last SetRot: the string (C_string.h)
// in front of the math header puts both there, the one header whose inline code fits (a guess; nothing here uses it).
// The matrix products are hand-written assembly: Make, Make4X4, S_matrix::RotateByMatrix and the vector-by-matrix
// products. The Xbox build has the same instructions, out of line where VC6 inlines them. Their tells: the inline
// assembler encodes a local's address with a 32-bit displacement (lea esi, r), and a block that reads this or a
// parameter by name keeps it in memory (this spilled to a stack slot).
// Parameter and local names are Insanity3D's where its code is the same (m1, m2, rtn, acos_val). The quaternion code
// is Nick Bobic's (Gamasutra, July 1998), with its names: QuatToMatrix's x2, xx, wx and 1.0 - (yy + zz) in SetRot3,
// RotationMatrix, GetDir and Make, QuatSlerp's to1, cosom, omega, sinom, scale0, scale1 and DELTA in Slerp.
#include <C_string.h>
#include "I3D/I3d_math.h"

#include <stdlib.h>

// The angle comparisons that need a constant other than MRG_ZERO (Bobic's article names DELTA but not its value)
#define QUAT_ONE_LIMIT (1.0 - MRG_ZERO)
#define DELTA 0.0001

// Nothing references it (3.76's public)
// GLOBAL: LS3DF 0x100a7cd8
// GLOBAL: LS3DF11 0x100a4cd8
float two = 2.0f;

// Reinterpret a bool's storage as a dword (the upper bytes are whatever the stack holds). Nothing calls it: the linker
// drops its copy.
uint __cdecl Bool2DWord(bool b)
{
    bool t = b;
    return *(uint *)&t;
}

// Reads a dword's low byte as a bool. Nothing calls it: the linker drops its copy.
bool __cdecl DWord2Bool(uint d)
{
    return *(bool *)&d;
}

// A float's bits as a dword. Nothing calls it: the linker drops its copy.
uint __cdecl Float2DWord(float f)
{
    float t = f;
    return *(uint *)&t;
}

// A dword's bits as a float. Nothing calls it: the linker drops its copy.
float __cdecl DWord2Float(uint d)
{
    uint t = d;
    return *(float *)&t;
}

// FUNCTION: LS3DF 0x1002cda0
// FUNCTION: LS3DF11 0x1002c0a0
float __cdecl RandFloat()
{
    return rand() / (float)RAND_MAX;
}

// FUNCTION: LS3DF 0x1002cdc0
// FUNCTION: LS3DF11 0x1002c0c0
S_matrix __stdcall RotateXMatrix(float angle)
{
    S_matrix m;
    m.Identity();
    float c = (float)cos(angle);
    float s = (float)sin(angle);
    m.m[1][1] = c;
    m.m[1][2] = s;
    m.m[2][1] = -s;
    m.m[2][2] = c;
    return m;
}

// FUNCTION: LS3DF 0x1002ce10
// FUNCTION: LS3DF11 0x1002c110
S_matrix __stdcall RotateYMatrix(float angle)
{
    S_matrix m;
    m.Identity();
    float c = (float)cos(angle);
    float s = (float)sin(angle);
    m.m[0][0] = c;
    m.m[0][2] = s;
    m.m[2][0] = -s;
    m.m[2][2] = c;
    return m;
}

// FUNCTION: LS3DF 0x1002ce60
// FUNCTION: LS3DF11 0x1002c160
S_matrix __stdcall RotateZMatrix(float angle)
{
    S_matrix m;
    m.Identity();
    float c = (float)cos(angle);
    float s = (float)sin(angle);
    m.m[0][0] = c;
    m.m[0][1] = s;
    m.m[1][0] = -s;
    m.m[1][1] = c;
    return m;
}

// FUNCTION: LS3DF 0x1002ceb0
// FUNCTION: LS3DF11 0x1002c1b0
float S_vector2::AngleTo(const S_vector2 &v) const
{
    float f = (float)sqrt(v.Square() * Square());
    if (f < MRG_ZERO)
        return 0.0f;
    return (float)acos(Dot(v) / f);
}

// FUNCTION: LS3DF 0x1002cf20
// FUNCTION: LS3DF11 0x1002c220
void S_matrix::Identity()
{
    *this = IdentityMatrix;
}

// The rotation part only: the position is rotated too, not moved
// FUNCTION: LS3DF 0x1002cf40
// FUNCTION: LS3DF11 0x1002c240
S_matrix S_matrix::RotateByMatrix(const S_matrix &mat) const
{
    S_matrix r;
    __asm {
        mov eax, this
        mov ebx, mat
        lea edi, r
        fld dword ptr [eax]
        mov dword ptr [edi + 0xc], 0
        fmul dword ptr [ebx]
        fld dword ptr [eax + 0x4]
        fmul dword ptr [ebx + 0x10]
        faddp st(1), st
        fld dword ptr [eax + 0x8]
        fmul dword ptr [ebx + 0x20]
        faddp st(1), st
        fstp dword ptr [edi]
        fld dword ptr [eax]
        fmul dword ptr [ebx + 0x4]
        fld dword ptr [eax + 0x4]
        fmul dword ptr [ebx + 0x14]
        faddp st(1), st
        fld dword ptr [eax + 0x8]
        fmul dword ptr [ebx + 0x24]
        faddp st(1), st
        fstp dword ptr [edi + 0x4]
        fld dword ptr [eax]
        fmul dword ptr [ebx + 0x8]
        fld dword ptr [eax + 0x4]
        fmul dword ptr [ebx + 0x18]
        faddp st(1), st
        fld dword ptr [eax + 0x8]
        fmul dword ptr [ebx + 0x28]
        faddp st(1), st
        fstp dword ptr [edi + 0x8]
        fld dword ptr [eax + 0x10]
        mov dword ptr [edi + 0x1c], 0
        fmul dword ptr [ebx]
        fld dword ptr [eax + 0x14]
        fmul dword ptr [ebx + 0x10]
        faddp st(1), st
        fld dword ptr [eax + 0x18]
        fmul dword ptr [ebx + 0x20]
        faddp st(1), st
        fstp dword ptr [edi + 0x10]
        fld dword ptr [eax + 0x10]
        fmul dword ptr [ebx + 0x4]
        fld dword ptr [eax + 0x14]
        fmul dword ptr [ebx + 0x14]
        faddp st(1), st
        fld dword ptr [eax + 0x18]
        fmul dword ptr [ebx + 0x24]
        faddp st(1), st
        fstp dword ptr [edi + 0x14]
        fld dword ptr [eax + 0x10]
        fmul dword ptr [ebx + 0x8]
        fld dword ptr [eax + 0x14]
        fmul dword ptr [ebx + 0x18]
        faddp st(1), st
        fld dword ptr [eax + 0x18]
        fmul dword ptr [ebx + 0x28]
        faddp st(1), st
        fstp dword ptr [edi + 0x18]
        fld dword ptr [eax + 0x20]
        mov dword ptr [edi + 0x2c], 0
        fmul dword ptr [ebx]
        fld dword ptr [eax + 0x24]
        fmul dword ptr [ebx + 0x10]
        faddp st(1), st
        fld dword ptr [eax + 0x28]
        fmul dword ptr [ebx + 0x20]
        faddp st(1), st
        fstp dword ptr [edi + 0x20]
        fld dword ptr [eax + 0x20]
        fmul dword ptr [ebx + 0x4]
        fld dword ptr [eax + 0x24]
        fmul dword ptr [ebx + 0x14]
        faddp st(1), st
        fld dword ptr [eax + 0x28]
        fmul dword ptr [ebx + 0x24]
        faddp st(1), st
        fstp dword ptr [edi + 0x24]
        fld dword ptr [eax + 0x20]
        fmul dword ptr [ebx + 0x8]
        fld dword ptr [eax + 0x24]
        fmul dword ptr [ebx + 0x18]
        faddp st(1), st
        fld dword ptr [eax + 0x28]
        fmul dword ptr [ebx + 0x28]
        faddp st(1), st
        fstp dword ptr [edi + 0x28]
        fld dword ptr [eax + 0x30]
        mov dword ptr [edi + 0x3c], 0x3f800000
        fmul dword ptr [ebx]
        fld dword ptr [eax + 0x34]
        fmul dword ptr [ebx + 0x10]
        faddp st(1), st
        fld dword ptr [eax + 0x38]
        fmul dword ptr [ebx + 0x20]
        faddp st(1), st
        fstp dword ptr [edi + 0x30]
        fld dword ptr [eax + 0x30]
        fmul dword ptr [ebx + 0x4]
        fld dword ptr [eax + 0x34]
        fmul dword ptr [ebx + 0x14]
        faddp st(1), st
        fld dword ptr [eax + 0x38]
        fmul dword ptr [ebx + 0x24]
        faddp st(1), st
        fstp dword ptr [edi + 0x34]
        fld dword ptr [eax + 0x30]
        fmul dword ptr [ebx + 0x8]
        fld dword ptr [eax + 0x34]
        fmul dword ptr [ebx + 0x18]
        faddp st(1), st
        fld dword ptr [eax + 0x38]
        fmul dword ptr [ebx + 0x28]
        faddp st(1), st
        fstp dword ptr [edi + 0x38]
    }
    return r;
}

// Sets the matrix to the inverse of mat, an affine matrix; a singular one gives the identity
// FUNCTION: LS3DF 0x1002d0b0
// FUNCTION: LS3DF11 0x1002c3b0
bool S_matrix::Inverse(const S_matrix &mat)
{
    m[0][0] = mat.m[1][1] * mat.m[2][2] - mat.m[2][1] * mat.m[1][2];
    m[1][0] = mat.m[2][2] * mat.m[1][0] - mat.m[2][0] * mat.m[1][2];
    m[2][0] = mat.m[2][1] * mat.m[1][0] - mat.m[1][1] * mat.m[2][0];
    float det = mat.m[0][0] * m[0][0] - m[1][0] * mat.m[0][1] + m[2][0] * mat.m[0][2];
    if (fabs(det) < MRG_ZERO) {
        Identity();
        return false;
    }
    det = 1.0f / det;
    m[0][0] = det * m[0][0];
    m[0][1] = -(mat.m[2][2] * mat.m[0][1] - mat.m[2][1] * mat.m[0][2]) * det;
    m[0][2] = (mat.m[1][2] * mat.m[0][1] - mat.m[0][2] * mat.m[1][1]) * det;
    m[0][3] = 0.0f;
    m[1][0] = -det * m[1][0];
    m[1][1] = (mat.m[0][0] * mat.m[2][2] - mat.m[0][2] * mat.m[2][0]) * det;
    m[1][2] = -(mat.m[0][0] * mat.m[1][2] - mat.m[0][2] * mat.m[1][0]) * det;
    m[1][3] = 0.0f;
    m[2][0] = det * m[2][0];
    m[2][1] = -(mat.m[2][1] * mat.m[0][0] - mat.m[2][0] * mat.m[0][1]) * det;
    m[2][2] = (mat.m[1][1] * mat.m[0][0] - mat.m[1][0] * mat.m[0][1]) * det;
    m[2][3] = 0.0f;
    m[3][0] = -(mat.m[3][0] * m[0][0] + mat.m[3][1] * m[1][0] + mat.m[3][2] * m[2][0]);
    m[3][1] = -(mat.m[3][0] * m[0][1] + mat.m[3][1] * m[1][1] + mat.m[3][2] * m[2][1]);
    m[3][2] = -(mat.m[3][0] * m[0][2] + mat.m[3][1] * m[1][2] + mat.m[3][2] * m[2][2]);
    m[3][3] = 1.0f;
    return true;
}

// FUNCTION: LS3DF 0x1002d220
// FUNCTION: LS3DF11 0x1002c520
S_matrix &S_matrix::operator*=(const S_matrix &mat)
{
    S_matrix tmp;
    tmp.Make(*this, mat);
    *this = tmp;
    return *this;
}

// FUNCTION: LS3DF 0x1002d3a0
// FUNCTION: LS3DF11 0x1002c6a0
S_matrix S_matrix::operator*(const S_matrix &mat) const
{
    S_matrix rtn;
    rtn.Make(*this, mat);
    return rtn;
}

// this = a * b for affine matrices (Insanity3D's name, next to Make4X4). The PC inlines it into operator*= and
// operator*, so /OPT:REF drops it; the Xbox build keeps it out of line (0x20f590), as its compiler doesn't inline
// assembly.
S_matrix &S_matrix::Make(const S_matrix &m1, const S_matrix &m2)
{
    __asm {
        mov eax, m1
        mov ebx, m2
        mov edi, this
        fld dword ptr [eax]
        mov dword ptr [edi + 0xc], 0
        fmul dword ptr [ebx]
        fld dword ptr [eax + 0x4]
        fmul dword ptr [ebx + 0x10]
        faddp st(1), st
        fld dword ptr [eax + 0x8]
        fmul dword ptr [ebx + 0x20]
        faddp st(1), st
        fstp dword ptr [edi]
        fld dword ptr [eax]
        fmul dword ptr [ebx + 0x4]
        fld dword ptr [eax + 0x4]
        fmul dword ptr [ebx + 0x14]
        faddp st(1), st
        fld dword ptr [eax + 0x8]
        fmul dword ptr [ebx + 0x24]
        faddp st(1), st
        fstp dword ptr [edi + 0x4]
        fld dword ptr [eax]
        fmul dword ptr [ebx + 0x8]
        fld dword ptr [eax + 0x4]
        fmul dword ptr [ebx + 0x18]
        faddp st(1), st
        fld dword ptr [eax + 0x8]
        fmul dword ptr [ebx + 0x28]
        faddp st(1), st
        fstp dword ptr [edi + 0x8]
        fld dword ptr [eax + 0x10]
        mov dword ptr [edi + 0x1c], 0
        fmul dword ptr [ebx]
        fld dword ptr [eax + 0x14]
        fmul dword ptr [ebx + 0x10]
        faddp st(1), st
        fld dword ptr [eax + 0x18]
        fmul dword ptr [ebx + 0x20]
        faddp st(1), st
        fstp dword ptr [edi + 0x10]
        fld dword ptr [eax + 0x10]
        fmul dword ptr [ebx + 0x4]
        fld dword ptr [eax + 0x14]
        fmul dword ptr [ebx + 0x14]
        faddp st(1), st
        fld dword ptr [eax + 0x18]
        fmul dword ptr [ebx + 0x24]
        faddp st(1), st
        fstp dword ptr [edi + 0x14]
        fld dword ptr [eax + 0x10]
        fmul dword ptr [ebx + 0x8]
        fld dword ptr [eax + 0x14]
        fmul dword ptr [ebx + 0x18]
        faddp st(1), st
        fld dword ptr [eax + 0x18]
        fmul dword ptr [ebx + 0x28]
        faddp st(1), st
        fstp dword ptr [edi + 0x18]
        fld dword ptr [eax + 0x20]
        mov dword ptr [edi + 0x2c], 0
        fmul dword ptr [ebx]
        fld dword ptr [eax + 0x24]
        fmul dword ptr [ebx + 0x10]
        faddp st(1), st
        fld dword ptr [eax + 0x28]
        fmul dword ptr [ebx + 0x20]
        faddp st(1), st
        fstp dword ptr [edi + 0x20]
        fld dword ptr [eax + 0x20]
        fmul dword ptr [ebx + 0x4]
        fld dword ptr [eax + 0x24]
        fmul dword ptr [ebx + 0x14]
        faddp st(1), st
        fld dword ptr [eax + 0x28]
        fmul dword ptr [ebx + 0x24]
        faddp st(1), st
        fstp dword ptr [edi + 0x24]
        fld dword ptr [eax + 0x20]
        fmul dword ptr [ebx + 0x8]
        fld dword ptr [eax + 0x24]
        fmul dword ptr [ebx + 0x18]
        faddp st(1), st
        fld dword ptr [eax + 0x28]
        fmul dword ptr [ebx + 0x28]
        faddp st(1), st
        fstp dword ptr [edi + 0x28]
        fld dword ptr [eax + 0x30]
        mov dword ptr [edi + 0x3c], 0x3f800000
        fmul dword ptr [ebx]
        fadd dword ptr [ebx + 0x30]
        fld dword ptr [eax + 0x34]
        fmul dword ptr [ebx + 0x10]
        faddp st(1), st
        fld dword ptr [eax + 0x38]
        fmul dword ptr [ebx + 0x20]
        faddp st(1), st
        fstp dword ptr [edi + 0x30]
        fld dword ptr [eax + 0x30]
        fmul dword ptr [ebx + 0x4]
        fadd dword ptr [ebx + 0x34]
        fld dword ptr [eax + 0x34]
        fmul dword ptr [ebx + 0x14]
        faddp st(1), st
        fld dword ptr [eax + 0x38]
        fmul dword ptr [ebx + 0x24]
        faddp st(1), st
        fstp dword ptr [edi + 0x34]
        fld dword ptr [eax + 0x30]
        fmul dword ptr [ebx + 0x8]
        fadd dword ptr [ebx + 0x38]
        fld dword ptr [eax + 0x34]
        fmul dword ptr [ebx + 0x18]
        faddp st(1), st
        fld dword ptr [eax + 0x38]
        fmul dword ptr [ebx + 0x28]
        faddp st(1), st
        fstp dword ptr [edi + 0x38]
    }
    return *this;
}

// FUNCTION: LS3DF 0x1002d520
// FUNCTION: LS3DF11 0x1002c820
S_matrix S_matrix::Mult4X4(const S_matrix &mat) const
{
    S_matrix ret;
    ret.Make4X4(*this, mat);
    return ret;
}

// The full 4x4 product a * b
// FUNCTION: LS3DF 0x1002d780
// FUNCTION: LS3DF11 0x1002ca80
S_matrix &S_matrix::Make4X4(const S_matrix &m1, const S_matrix &m2)
{
    __asm {
        mov esi, m1
        mov edi, m2
        mov eax, this
        fld dword ptr [esi]
        fmul dword ptr [edi]
        fld dword ptr [esi + 0x4]
        fmul dword ptr [edi + 0x10]
        fld dword ptr [esi + 0x8]
        fmul dword ptr [edi + 0x20]
        fld dword ptr [esi + 0xc]
        fmul dword ptr [edi + 0x30]
        faddp st(1), st
        fxch st(2)
        faddp st(1), st
        faddp st(1), st
        fstp dword ptr [eax]
        fld dword ptr [esi]
        fmul dword ptr [edi + 0x4]
        fld dword ptr [esi + 0x4]
        fmul dword ptr [edi + 0x14]
        fld dword ptr [esi + 0x8]
        fmul dword ptr [edi + 0x24]
        fld dword ptr [esi + 0xc]
        fmul dword ptr [edi + 0x34]
        faddp st(1), st
        fxch st(2)
        faddp st(1), st
        faddp st(1), st
        fstp dword ptr [eax + 0x4]
        fld dword ptr [esi]
        fmul dword ptr [edi + 0x8]
        fld dword ptr [esi + 0x4]
        fmul dword ptr [edi + 0x18]
        fld dword ptr [esi + 0x8]
        fmul dword ptr [edi + 0x28]
        fld dword ptr [esi + 0xc]
        fmul dword ptr [edi + 0x38]
        faddp st(1), st
        fxch st(2)
        faddp st(1), st
        faddp st(1), st
        fstp dword ptr [eax + 0x8]
        fld dword ptr [esi]
        fmul dword ptr [edi + 0xc]
        fld dword ptr [esi + 0x4]
        fmul dword ptr [edi + 0x1c]
        fld dword ptr [esi + 0x8]
        fmul dword ptr [edi + 0x2c]
        fld dword ptr [esi + 0xc]
        fmul dword ptr [edi + 0x3c]
        faddp st(1), st
        fxch st(2)
        faddp st(1), st
        faddp st(1), st
        fstp dword ptr [eax + 0xc]
        fld dword ptr [esi + 0x10]
        fmul dword ptr [edi]
        fld dword ptr [esi + 0x14]
        fmul dword ptr [edi + 0x10]
        fld dword ptr [esi + 0x18]
        fmul dword ptr [edi + 0x20]
        fld dword ptr [esi + 0x1c]
        fmul dword ptr [edi + 0x30]
        faddp st(1), st
        fxch st(2)
        faddp st(1), st
        faddp st(1), st
        fstp dword ptr [eax + 0x10]
        fld dword ptr [esi + 0x10]
        fmul dword ptr [edi + 0x4]
        fld dword ptr [esi + 0x14]
        fmul dword ptr [edi + 0x14]
        fld dword ptr [esi + 0x18]
        fmul dword ptr [edi + 0x24]
        fld dword ptr [esi + 0x1c]
        fmul dword ptr [edi + 0x34]
        faddp st(1), st
        fxch st(2)
        faddp st(1), st
        faddp st(1), st
        fstp dword ptr [eax + 0x14]
        fld dword ptr [esi + 0x10]
        fmul dword ptr [edi + 0x8]
        fld dword ptr [esi + 0x14]
        fmul dword ptr [edi + 0x18]
        fld dword ptr [esi + 0x18]
        fmul dword ptr [edi + 0x28]
        fld dword ptr [esi + 0x1c]
        fmul dword ptr [edi + 0x38]
        faddp st(1), st
        fxch st(2)
        faddp st(1), st
        faddp st(1), st
        fstp dword ptr [eax + 0x18]
        fld dword ptr [esi + 0x10]
        fmul dword ptr [edi + 0xc]
        fld dword ptr [esi + 0x14]
        fmul dword ptr [edi + 0x1c]
        fld dword ptr [esi + 0x18]
        fmul dword ptr [edi + 0x2c]
        fld dword ptr [esi + 0x1c]
        fmul dword ptr [edi + 0x3c]
        faddp st(1), st
        fxch st(2)
        faddp st(1), st
        faddp st(1), st
        fstp dword ptr [eax + 0x1c]
        fld dword ptr [esi + 0x20]
        fmul dword ptr [edi]
        fld dword ptr [esi + 0x24]
        fmul dword ptr [edi + 0x10]
        fld dword ptr [esi + 0x28]
        fmul dword ptr [edi + 0x20]
        fld dword ptr [esi + 0x2c]
        fmul dword ptr [edi + 0x30]
        faddp st(1), st
        fxch st(2)
        faddp st(1), st
        faddp st(1), st
        fstp dword ptr [eax + 0x20]
        fld dword ptr [esi + 0x20]
        fmul dword ptr [edi + 0x4]
        fld dword ptr [esi + 0x24]
        fmul dword ptr [edi + 0x14]
        fld dword ptr [esi + 0x28]
        fmul dword ptr [edi + 0x24]
        fld dword ptr [esi + 0x2c]
        fmul dword ptr [edi + 0x34]
        faddp st(1), st
        fxch st(2)
        faddp st(1), st
        faddp st(1), st
        fstp dword ptr [eax + 0x24]
        fld dword ptr [esi + 0x20]
        fmul dword ptr [edi + 0x8]
        fld dword ptr [esi + 0x24]
        fmul dword ptr [edi + 0x18]
        fld dword ptr [esi + 0x28]
        fmul dword ptr [edi + 0x28]
        fld dword ptr [esi + 0x2c]
        fmul dword ptr [edi + 0x38]
        faddp st(1), st
        fxch st(2)
        faddp st(1), st
        faddp st(1), st
        fstp dword ptr [eax + 0x28]
        fld dword ptr [esi + 0x20]
        fmul dword ptr [edi + 0xc]
        fld dword ptr [esi + 0x24]
        fmul dword ptr [edi + 0x1c]
        fld dword ptr [esi + 0x28]
        fmul dword ptr [edi + 0x2c]
        fld dword ptr [esi + 0x2c]
        fmul dword ptr [edi + 0x3c]
        faddp st(1), st
        fxch st(2)
        faddp st(1), st
        faddp st(1), st
        fstp dword ptr [eax + 0x2c]
        fld dword ptr [esi + 0x30]
        fmul dword ptr [edi]
        fld dword ptr [esi + 0x34]
        fmul dword ptr [edi + 0x10]
        fld dword ptr [esi + 0x38]
        fmul dword ptr [edi + 0x20]
        fld dword ptr [esi + 0x3c]
        fmul dword ptr [edi + 0x30]
        faddp st(1), st
        fxch st(2)
        faddp st(1), st
        faddp st(1), st
        fstp dword ptr [eax + 0x30]
        fld dword ptr [esi + 0x30]
        fmul dword ptr [edi + 0x4]
        fld dword ptr [esi + 0x34]
        fmul dword ptr [edi + 0x14]
        fld dword ptr [esi + 0x38]
        fmul dword ptr [edi + 0x24]
        fld dword ptr [esi + 0x3c]
        fmul dword ptr [edi + 0x34]
        faddp st(1), st
        fxch st(2)
        faddp st(1), st
        faddp st(1), st
        fstp dword ptr [eax + 0x34]
        fld dword ptr [esi + 0x30]
        fmul dword ptr [edi + 0x8]
        fld dword ptr [esi + 0x34]
        fmul dword ptr [edi + 0x18]
        fld dword ptr [esi + 0x38]
        fmul dword ptr [edi + 0x28]
        fld dword ptr [esi + 0x3c]
        fmul dword ptr [edi + 0x38]
        faddp st(1), st
        fxch st(2)
        faddp st(1), st
        faddp st(1), st
        fstp dword ptr [eax + 0x38]
        fld dword ptr [esi + 0x30]
        fmul dword ptr [edi + 0xc]
        fld dword ptr [esi + 0x34]
        fmul dword ptr [edi + 0x1c]
        fld dword ptr [esi + 0x38]
        fmul dword ptr [edi + 0x2c]
        fld dword ptr [esi + 0x3c]
        fmul dword ptr [edi + 0x3c]
        faddp st(1), st
        fxch st(2)
        faddp st(1), st
        faddp st(1), st
        fstp dword ptr [eax + 0x3c]
    }
    return *this;
}

// A rotation that turns the z axis into dir
// FUNCTION: LS3DF 0x1002d9d0
// FUNCTION: LS3DF11 0x1002ccd0
void S_matrix::SetDir(const S_vector &dir)
{
    Identity();
    (*this)(2).SetNormalized(dir);
    float sq = dir.z * dir.z + dir.x * dir.x;
    if (sq > MRG_ZERO) {
        if (fabs(sq - 1.0f) < MRG_ZERO) {
            m[0][0] = dir.z;
            m[0][2] = -dir.x;
        } else {
            float f = 1.0f / (float)sqrt(sq);
            m[0][0] = dir.z * f;
            m[0][2] = -(dir.x * f);
        }
    }
    if (fabs(dir.z) + fabs(dir.x) > MRG_ZERO)
        (*this)(0).SetNormalized(S_vector(dir.z, 0.0f, -dir.x));
    (*this)(1) = -(*this)(0).Cross(dir);
}

// The rotation part only: the z axis along dir, the y axis towards up
// FUNCTION: LS3DF 0x1002dcf0
// FUNCTION: LS3DF11 0x1002cff0
void S_matrix::SetDir3(const S_vector &dir, const S_vector &up)
{
    (*this)(2).SetNormalized(dir);
    S_vector u = up - (*this)(2) * up.Dot((*this)(2));
    if (u.Dot(u) < MRG_ZERO) {
        u = S_vector(0.0f, 0.0f, 1.0f) - (*this)(2) * (*this)(2).z;
        if (u.Dot(u) < MRG_ZERO) {
            u = S_vector(0.0f, 1.0f, 0.0f) - (*this)(2) * (*this)(2).y;
            if (u.Dot(u) < MRG_ZERO)
                u = S_vector(0.0f, 1.0f, 0.0f);
        }
    }
    (*this)(1).SetNormalized(u);
    (*this)(0).SetNormalized(u.Cross(dir));
}

// FUNCTION: LS3DF 0x1002e030
// FUNCTION: LS3DF11 0x1002d330
void S_matrix::SetDir(const S_vector &dir, const S_vector &up)
{
    SetDir3(dir, up);
    m[0][3] = 0.0f;
    m[1][3] = 0.0f;
    m[2][3] = 0.0f;
    m[3][0] = 0.0f;
    m[3][1] = 0.0f;
    m[3][2] = 0.0f;
    m[3][3] = 1.0f;
}

// FUNCTION: LS3DF 0x1002e070
// FUNCTION: LS3DF11 0x1002d370
void S_matrix::SetRot3(const S_quat &q)
{
    if (fabs(q.s) >= QUAT_ONE_LIMIT) {
        (*this)(0) = IdentityMatrix(0);
        (*this)(1) = IdentityMatrix(1);
        (*this)(2) = IdentityMatrix(2);
        return;
    }
    float x2 = q.v.x + q.v.x;
    float y2 = q.v.y + q.v.y;
    float z2 = q.v.z + q.v.z;
    float xx = q.v.x * x2;
    float xy = q.v.x * y2;
    float xz = q.v.x * z2;
    float yy = q.v.y * y2;
    float yz = q.v.y * z2;
    float zz = q.v.z * z2;
    float wx = q.s * x2;
    float wy = q.s * y2;
    float wz = q.s * z2;
    m[0][0] = 1.0f - (yy + zz);
    m[0][1] = xy - wz;
    m[0][2] = xz + wy;
    m[1][0] = xy + wz;
    m[1][1] = 1.0f - (xx + zz);
    m[1][2] = yz - wx;
    m[2][0] = xz - wy;
    m[2][1] = yz + wx;
    m[2][2] = 1.0f - (xx + yy);
}

// FUNCTION: LS3DF 0x1002e1c0
// FUNCTION: LS3DF11 0x1002d4c0
void S_matrix::SetRot(const S_quat &q)
{
    SetRot3(q);
    m[0][3] = 0.0f;
    m[1][3] = 0.0f;
    m[2][3] = 0.0f;
    m[3][0] = 0.0f;
    m[3][1] = 0.0f;
    m[3][2] = 0.0f;
    m[3][3] = 1.0f;
}

// The rotation of mat without its scale
// FUNCTION: LS3DF 0x1002e1f0
// FUNCTION: LS3DF11 0x1002d4f0
void S_matrix::SetRot(const S_matrix &mat)
{
    (*this)(0) = mat(0);
    (*this)(1) = mat(1);
    (*this)(2) = mat(2);
    float sq = m[0][0] * m[0][0] + m[1][0] * m[1][0] + m[2][0] * m[2][0];
    if (fabs(sq - 1.0f) > MRG_ZERO) {
        float f = 1.0f / (float)sqrt(sq);
        m[0][0] *= f;
        m[1][0] *= f;
        m[2][0] *= f;
    }
    sq = m[0][1] * m[0][1] + m[1][1] * m[1][1] + m[2][1] * m[2][1];
    if (fabs(sq - 1.0f) > MRG_ZERO) {
        float f = 1.0f / (float)sqrt(sq);
        m[0][1] *= f;
        m[1][1] *= f;
        m[2][1] *= f;
    }
    sq = m[0][2] * m[0][2] + m[1][2] * m[1][2] + m[2][2] * m[2][2];
    if (fabs(sq - 1.0f) > MRG_ZERO) {
        float f = 1.0f / (float)sqrt(sq);
        m[0][2] *= f;
        m[1][2] *= f;
        m[2][2] *= f;
    }
    m[0][3] = 0.0f;
    m[1][3] = 0.0f;
    m[2][3] = 0.0f;
    m[3][0] = 0.0f;
    m[3][1] = 0.0f;
    m[3][2] = 0.0f;
    m[3][3] = 1.0f;
}

// FUNCTION: LS3DF 0x1002e3a0
// FUNCTION: LS3DF11 0x1002d6a0
S_vector S_matrix::GetScale() const
{
    return S_vector((*this)(0).Magnitude(), (*this)(1).Magnitude(), (*this)(2).Magnitude());
}

// FUNCTION: LS3DF 0x1002e510
// FUNCTION: LS3DF11 0x1002d810
S_vector S_matrix::GetScale2() const
{
    return S_vector((*this)(0).Magnitude2(), (*this)(1).Magnitude2(), (*this)(2).Magnitude2());
}

// The mean scale
// FUNCTION: LS3DF 0x1002e580
// FUNCTION: LS3DF11 0x1002d880
float S_matrix::GetUScale() const
{
    return ((*this)(0).Magnitude() + (*this)(1).Magnitude() + (*this)(2).Magnitude()) / 3.0f;
}

// The cosine of half the angle
// FUNCTION: LS3DF 0x1002e710
// FUNCTION: LS3DF11 0x1002da10
float S_vector::CosAngleTo(const S_vector &v) const
{
    float c = Dot(v) / sqrt(Magnitude2() * v.Magnitude2());
    return (float)sqrt((c + 1.0f) * 0.5f);
}

// FUNCTION: LS3DF 0x1002e7a0
// FUNCTION: LS3DF11 0x1002daa0
float S_vector::AngleTo(const S_vector &v) const
{
    float f = Magnitude() * v.Magnitude();
    if (f < MRG_ZERO)
        return 0.0f;
    float acos_val = Dot(v) / f;
    return (float)acos(Min(Max(acos_val, -1.0f), 1.0f));
}

// FUNCTION: LS3DF 0x1002e920
// FUNCTION: LS3DF11 0x1002dc20
S_vector &S_vector::operator*=(const S_matrix &m)
{
    float fx = x * m.m[0][0] + y * m.m[1][0] + z * m.m[2][0] + m.m[3][0];
    float fy = x * m.m[0][1] + y * m.m[1][1] + z * m.m[2][1] + m.m[3][1];
    float fz = x * m.m[0][2] + y * m.m[1][2] + z * m.m[2][2] + m.m[3][2];
    // The original stores z first
    z = fz;
    x = fx;
    y = fy;
    return *this;
}

// FUNCTION: LS3DF 0x1002e980
// FUNCTION: LS3DF11 0x1002dc80
S_vector S_vector::operator*(const S_matrix &m) const
{
    S_vector rtn;
    __asm {
        mov eax, this
        mov edx, m
        lea esi, rtn
        fld dword ptr [eax]
        fmul dword ptr [edx]
        fadd dword ptr [edx + 0x30]
        fld dword ptr [eax + 0x4]
        fmul dword ptr [edx + 0x10]
        faddp st(1), st
        fld dword ptr [eax + 0x8]
        fmul dword ptr [edx + 0x20]
        faddp st(1), st
        fstp dword ptr [esi]
        fld dword ptr [eax]
        fmul dword ptr [edx + 0x4]
        fadd dword ptr [edx + 0x34]
        fld dword ptr [eax + 0x4]
        fmul dword ptr [edx + 0x14]
        faddp st(1), st
        fld dword ptr [eax + 0x8]
        fmul dword ptr [edx + 0x24]
        faddp st(1), st
        fstp dword ptr [esi + 0x4]
        fld dword ptr [eax]
        fmul dword ptr [edx + 0x8]
        fadd dword ptr [edx + 0x38]
        fld dword ptr [eax + 0x4]
        fmul dword ptr [edx + 0x18]
        faddp st(1), st
        fld dword ptr [eax + 0x8]
        fmul dword ptr [edx + 0x28]
        faddp st(1), st
        fstp dword ptr [esi + 0x8]
    }
    return rtn;
}

// FUNCTION: LS3DF 0x1002ea10
// FUNCTION: LS3DF11 0x1002dd10
S_vector S_vector::RotateByMatrix(const S_matrix &m) const
{
    S_vector rtn;
    __asm {
        mov eax, this
        mov edx, m
        lea esi, rtn
        fld dword ptr [eax]
        fmul dword ptr [edx]
        fld dword ptr [eax + 0x4]
        fmul dword ptr [edx + 0x10]
        faddp st(1), st
        fld dword ptr [eax + 0x8]
        fmul dword ptr [edx + 0x20]
        faddp st(1), st
        fstp dword ptr [esi]
        fld dword ptr [eax]
        fmul dword ptr [edx + 0x4]
        fld dword ptr [eax + 0x4]
        fmul dword ptr [edx + 0x14]
        faddp st(1), st
        fld dword ptr [eax + 0x8]
        fmul dword ptr [edx + 0x24]
        faddp st(1), st
        fstp dword ptr [esi + 0x4]
        fld dword ptr [eax]
        fmul dword ptr [edx + 0x8]
        fld dword ptr [eax + 0x4]
        fmul dword ptr [edx + 0x18]
        faddp st(1), st
        fld dword ptr [eax + 0x8]
        fmul dword ptr [edx + 0x28]
        faddp st(1), st
        fstp dword ptr [esi + 0x8]
    }
    return rtn;
}

// RotateByMatrix with each axis of m normalized
// FUNCTION: LS3DF 0x1002eab0
// FUNCTION: LS3DF11 0x1002ddb0
S_vector S_vector::RotateByNormMatrix(const S_matrix &m) const
{
    S_vector rtn;
    __asm {
        mov eax, this
        mov edx, m
        lea esi, rtn
        fld dword ptr [eax]
        fmul dword ptr [edx]
        fld dword ptr [eax + 0x4]
        fmul dword ptr [edx + 0x10]
        faddp st(1), st
        fld dword ptr [eax + 0x8]
        fmul dword ptr [edx + 0x20]
        faddp st(1), st
        fstp dword ptr [esi]
        fld dword ptr [eax]
        fmul dword ptr [edx + 0x4]
        fld dword ptr [eax + 0x4]
        fmul dword ptr [edx + 0x14]
        faddp st(1), st
        fld dword ptr [eax + 0x8]
        fmul dword ptr [edx + 0x24]
        faddp st(1), st
        fstp dword ptr [esi + 0x4]
        fld dword ptr [eax]
        fmul dword ptr [edx + 0x8]
        fld dword ptr [eax + 0x4]
        fmul dword ptr [edx + 0x18]
        faddp st(1), st
        fld dword ptr [eax + 0x8]
        fmul dword ptr [edx + 0x28]
        faddp st(1), st
        fstp dword ptr [esi + 0x8]
    }
    float sq = m.m[0][0] * m.m[0][0] + m.m[1][0] * m.m[1][0] + m.m[2][0] * m.m[2][0];
    if (fabs(sq - 1.0f) > MRG_ZERO)
        rtn.x /= (float)sqrt(sq);
    sq = m.m[0][1] * m.m[0][1] + m.m[1][1] * m.m[1][1] + m.m[2][1] * m.m[2][1];
    if (fabs(sq - 1.0f) > MRG_ZERO)
        rtn.y /= (float)sqrt(sq);
    sq = m.m[0][2] * m.m[0][2] + m.m[1][2] * m.m[1][2] + m.m[2][2] * m.m[2][2];
    if (fabs(sq - 1.0f) > MRG_ZERO)
        rtn.z /= (float)sqrt(sq);
    return rtn;
}

// FUNCTION: LS3DF 0x1002ec00
// FUNCTION: LS3DF11 0x1002df00
S_matrix S_quat::RotationMatrix() const
{
    S_matrix m;
    if (fabs(s) >= 1.0) {
        m.Identity();
        // A copy into the result of its own, as PS2 has: one return after both branches schedules the copy otherwise
        return m;
    }
    m.m[0][3] = 0.0f;
    m.m[1][3] = 0.0f;
    m.m[2][3] = 0.0f;
    m.m[3][0] = 0.0f;
    m.m[3][1] = 0.0f;
    m.m[3][2] = 0.0f;
    m.m[3][3] = 1.0f;
    float x2 = v.x + v.x;
    float y2 = v.y + v.y;
    float z2 = v.z + v.z;
    float xx = v.x * x2;
    float xy = v.x * y2;
    float xz = v.x * z2;
    float yy = v.y * y2;
    float yz = v.y * z2;
    float zz = v.z * z2;
    float wx = s * x2;
    float wy = s * y2;
    float wz = s * z2;
    m.m[0][0] = 1.0f - (yy + zz);
    m.m[0][1] = xy - wz;
    m.m[0][2] = xz + wy;
    m.m[1][0] = xy + wz;
    m.m[1][1] = 1.0f - (xx + zz);
    m.m[1][2] = yz - wx;
    m.m[2][0] = xz - wy;
    m.m[2][1] = yz + wx;
    m.m[2][2] = 1.0f - (xx + yy);
    return m;
}

// The rotated z axis, the third row of RotationMatrix
// FUNCTION: LS3DF 0x1002ed60
// FUNCTION: LS3DF11 0x1002e060
S_vector S_quat::GetDir() const
{
    if (fabs(s) >= 1.0)
        return S_vector(0.0f, 0.0f, 1.0f);
    float x2 = v.x + v.x;
    float y2 = v.y + v.y;
    float z2 = v.z + v.z;
    float xx = v.x * x2;
    float xz = v.x * z2;
    float yy = v.y * y2;
    float yz = v.y * z2;
    float wx = s * x2;
    float wy = s * y2;
    return S_vector(xz - wy, yz + wx, 1.0f - (xx + yy));
}

// FUNCTION: LS3DF 0x1002ee00
// FUNCTION: LS3DF11 0x1002e100
void S_quat::Make(const S_vector &axis, float angle)
{
    s = (float)cos(angle * 0.5f);
    v = axis * (float)sin(angle * 0.5f);
    float sq = v.x * v.x + v.y * v.y + v.z * v.z + s * s;
    if (fabs(sq - 1.0f) < MRG_ZERO)
        return;
    if (sq < MRG_ZERO) {
        v.Zero();
        s = 1.0f;
        return;
    }
    float f = 1.0f / (float)sqrt(sq);
    v *= f;
    s *= f;
}

// The rotation of a matrix whose rows may be scaled. A null matrix gives the identity, and one with an axis missing
// has it rebuilt from the other two and is tried again. Otherwise q1 turns the y axis into the y row, and q2, around
// that row, turns q1's x + y into the matrix's.
// PS2's algorithm, each block spelled as the PC's code shows: both degenerate exits are Identity() calls (PS2 has
// the same four stores at each; VC6 keeps one copy); the three fabs tests are >=, the rare case first; the second
// GetScale goes into a new local, and the recursion's result is copied member by member; the scale's reciprocals
// are a vector of their own (PS2 computes all three); the diagonal is assigned the scaled y row from a temporary
// and copied into y_axis before the x row is added (PS2's order and operator+=), the rows' elements read from the
// array; the constant quaternions use the four-float constructor, and both acos paths assign the axis and
// Normalize it in place; the rotated (1, 1, 0) is assigned an S_vector(...) in both branches (stores into its
// fields get merged with the other branch's and spill its products), each component a flat sum of two matrix
// elements (a pair in parentheses would stay a group); the cross product the last test reads is a local, as PS2
// has it. The locals are declared in the order of PS2's frame: each axis before its quaternion, the second pair
// before the rotated vector.
// With the two Identity() calls and no inline call for the elements, GetScale's and row 0's constructors stay out
// of line and q1 * q2 a call of S_quat::operator*, as in the original (Normalize's two forced bodies here charge
// the budget without adding source), and the function's own temporaries are few enough for the inliner's second
// block of variables to open where the original's does, which normal.Dot(diag)'s term order follows.
// FUNCTION: LS3DF 0x1002eef0
// FUNCTION: LS3DF11 0x1002e1f0
void S_quat::Make(const S_matrix &m)
{
    S_vector scale = m.GetScale();
    if (scale.x + scale.y + scale.z < MRG_ZERO) {
        Identity();
        return;
    }
    if (scale.x * scale.y * scale.z < MRG_ZERO) {
        // An axis is missing: rebuild it from the other two and try again
        S_matrix mm = m;
        if (scale.x < MRG_ZERO) {
            mm(0) = m(1).Cross(m(2));
            scale.x = mm(0).Magnitude();
            if (scale.x < MRG_ZERO) {
                mm(0) = S_vector(1.0f, 0.0f, 0.0f);
                scale.x = 1.0f;
            }
        }
        if (scale.y < MRG_ZERO) {
            mm(1) = m(0).Cross(m(2));
            scale.y = mm(1).Magnitude();
            if (scale.y < MRG_ZERO) {
                mm(1) = S_vector(0.0f, 1.0f, 0.0f);
                scale.y = 1.0f;
            }
        }
        if (scale.z < MRG_ZERO) {
            mm(2) = m(0).Cross(m(1));
            scale.z = mm(2).Magnitude();
            if (scale.z < MRG_ZERO) {
                mm(2) = S_vector(0.0f, 0.0f, 1.0f);
                scale.z = 1.0f;
            }
        }
        // VC6 merges the first exit into this one, so the first test jumps here
        S_vector scale2 = mm.GetScale();
        if (scale2.x * scale2.y * scale2.z < MRG_ZERO) {
            Identity();
            return;
        }
        S_quat q;
        q.Make(mm);
        v = q.v;
        s = q.s;
        return;
    }
    // Turn the y axis into the y row, then rotate around it to the x row. The rows are read element by element, which
    // addresses them from m (m(1).y would go through the address GetScale already took).
    S_vector inv_scale = S_vector(1.0f / scale.x, 1.0f / scale.y, 1.0f / scale.z);
    S_vector y_axis, diag;
    diag = S_vector(m.m[1][0] * inv_scale.y, m.m[1][1] * inv_scale.y, m.m[1][2] * inv_scale.y);
    y_axis = diag;
    diag += S_vector(m.m[0][0] * inv_scale.x, m.m[0][1] * inv_scale.x, m.m[0][2] * inv_scale.x);
    S_vector axis1;
    S_quat q1;
    if (fabs(y_axis.y) >= QUAT_ONE_LIMIT) {
        if (y_axis.y > 0.0f)
            q1 = S_quat(1.0f, 0.0f, 0.0f, 0.0f);
        else
            q1 = S_quat(0.0f, 0.0f, 0.0f, 1.0f);
    } else {
        axis1 = S_vector(y_axis.z, 0.0f, -y_axis.x);
        axis1.Normalize();
        q1.Make(-axis1, (float)acos(y_axis.y));
    }
    S_vector axis2;
    S_quat q2;
    // (1, 1, 0) rotated by q1: the sum of the first two rows of its matrix
    S_vector rot;
    if (fabs(q1.s) >= 1.0)
        rot = S_vector(1.0f, 1.0f, 0.0f);
    else {
        float x2 = q1.v.x + q1.v.x;
        float y2 = q1.v.y + q1.v.y;
        float z2 = q1.v.z + q1.v.z;
        float xx = q1.v.x * x2;
        float xy = q1.v.x * y2;
        float xz = q1.v.x * z2;
        float yy = q1.v.y * y2;
        float yz = q1.v.y * z2;
        float zz = q1.v.z * z2;
        float wx = q1.s * x2;
        float wy = q1.s * y2;
        float wz = q1.s * z2;
        rot = S_vector(1.0f - (yy + zz) + xy + wz, xy - wz + 1.0f - (xx + zz), xz + wy + yz - wx);
    }
    S_vector d1 = rot - y_axis;
    S_vector d2 = diag - y_axis;
    float d = d1.Dot(d2);
    if (fabs(d) >= QUAT_ONE_LIMIT) {
        S_vector normal = y_axis.Cross(d1);
        if (normal.Dot(diag) > 0.0f)
            q2.Make(-y_axis, d > 0.0f ? 0.0f : PI);
        else
            q2.Make(y_axis, d > 0.0f ? 0.0f : PI);
    } else {
        axis2 = d1.Cross(d2);
        axis2.Normalize();
        q2.Make(-axis2, (float)acos(d));
    }
    *this = q1 * q2;
}

// A rotation that turns the z axis into dir, then rolls around it
// FUNCTION: LS3DF 0x1002fb50
// FUNCTION: LS3DF11 0x1002ee50
void S_quat::SetDir(const S_vector &dir, float roll)
{
    S_matrix m;
    m.SetDir(dir);
    if (fabs(roll) > MRG_ZERO)
        m = RotateZMatrix(roll) * m;
    Make(m);
}

// FUNCTION: LS3DF 0x1002fd70
// FUNCTION: LS3DF11 0x1002f070
void S_quat::Inverse(S_vector &axis, float &angle) const
{
    axis = v;
    axis.Normalize();
    if (s >= 1.0f)
        angle = 0.0f;
    else if (s <= -1.0f)
        angle = PI * 2.0f;
    else
        angle = (float)acos(s) * 2.0f;
}

// shorten isn't read: the shorter arc is always taken (PS2's Slerp doesn't read it either)
// FUNCTION: LS3DF 0x1002fee0
// FUNCTION: LS3DF11 0x1002f1e0
S_quat S_quat::Slerp(const S_quat &q, float t, bool shorten) const
{
    float to1[4];
    float cosom = v.x * q.v.x + v.y * q.v.y + v.z * q.v.z + s * q.s;
    if (cosom < 0.0f) {
        cosom = -cosom;
        to1[0] = -q.v.x;
        to1[1] = -q.v.y;
        to1[2] = -q.v.z;
        to1[3] = -q.s;
    } else {
        to1[0] = q.v.x;
        to1[1] = q.v.y;
        to1[2] = q.v.z;
        to1[3] = q.s;
    }
    float scale0, scale1;
    if ((1.0f - cosom) > DELTA) {
        // Two divisions by sinom, which VC6 turns into one reciprocal and two multiplications
        float omega = (float)acos(cosom);
        float sinom = (float)sin(omega);
        scale0 = (float)sin((1.0f - t) * omega) / sinom;
        scale1 = (float)sin(t * omega) / sinom;
    } else {
        scale0 = 1.0f - t;
        scale1 = t;
    }
    S_quat r;
    r.v.x = scale0 * v.x + scale1 * to1[0];
    r.v.y = scale0 * v.y + scale1 * to1[1];
    r.v.z = scale0 * v.z + scale1 * to1[2];
    r.s = scale0 * s + scale1 * to1[3];
    return r;
}

// FUNCTION: LS3DF 0x10030040
// FUNCTION: LS3DF11 0x1002f340
S_quat S_quat::RotateByMatrix(const S_matrix &m) const
{
    S_quat q;
    q.Make(m);
    return *this * q;
}

// FUNCTION: LS3DF 0x10030140
// FUNCTION: LS3DF11 0x1002f440
void S_quat::Normalize()
{
    float sq = s * s + v.x * v.x + v.y * v.y + v.z * v.z;
    if (sq > MRG_ZERO) {
        if (fabs(sq - 1.0f) < MRG_ZERO)
            return;
        float f = 1.0f / (float)sqrt(sq);
        v.x *= f;
        v.y *= f;
        v.z *= f;
        s *= f;
        return;
    }
    if (v.x != 0.0f)
        v.x = v.x < 0.0f ? -1.0f : 1.0f;
    else if (v.z != 0.0f)
        v.z = v.z < 0.0f ? -1.0f : 1.0f;
    else
        v.y = v.y < 0.0f ? -1.0f : 1.0f;
    s = 0.0f;
}

// The line where the two planes meet: a point on it and its direction. Graphics Gems' method, which Insanity3D has
// with these names and the squares of the direction in a vector: three float locals compile differently.
// FUNCTION: LS3DF 0x10030290
// FUNCTION: LS3DF11 0x1002f590
bool S_plane::IntersectionLine(const S_plane &pl, S_vector &xpt, S_vector &xdir) const
{
    xdir = normal.Cross(pl.normal);
    S_vector dir2(xdir.x * xdir.x, xdir.y * xdir.y, xdir.z * xdir.z);
    float invdet;
    if (dir2.z > dir2.y && dir2.z > dir2.x && dir2.z > MRG_ZERO) {
        // a point on the xy plane
        invdet = 1.0f / xdir.z;
        xpt.x = normal.y * pl.d - pl.normal.y * d;
        xpt.y = pl.normal.x * d - normal.x * pl.d;
        xpt.z = 0.0f;
    } else if (dir2.y > dir2.x && dir2.y > MRG_ZERO) {
        // on the xz plane
        invdet = 1.0f / xdir.y;
        xpt.x = pl.normal.z * d - normal.z * pl.d;
        xpt.y = 0.0f;
        xpt.z = normal.x * pl.d - pl.normal.x * d;
    } else if (dir2.x > MRG_ZERO) {
        // on the yz plane
        invdet = 1.0f / xdir.x;
        xpt.x = 0.0f;
        xpt.y = normal.z * pl.d - pl.normal.z * d;
        xpt.z = pl.normal.y * d - normal.y * pl.d;
    } else
        return false;
    xpt.x *= invdet;
    xpt.y *= invdet;
    xpt.z *= invdet;
    float f = 1.0f / (float)sqrt(dir2.x + dir2.y + dir2.z);
    xdir.x *= f;
    xdir.y *= f;
    xdir.z *= f;
    return true;
}

// The closest points of two lines (p1 + u1 * dir1, p2 + u2 * dir2; Insanity3D has the same algorithm and names)
// FUNCTION: LS3DF 0x10030440
// FUNCTION: LS3DF11 0x1002f740
bool __stdcall LineLineIntersect(const S_vector &p1, const S_vector &dir1, const S_vector &p2, const S_vector &dir2,
    float &u1, float &u2)
{
    S_vector dir3 = p1 - p2;
    float d_2_2 = dir2.Magnitude2();
    float d_1_2 = dir1.Dot(dir2);
    float denom = dir1.Magnitude2() * d_2_2 - d_1_2 * d_1_2;
    if (IsAbsMrgZero(denom))
        return false;
    float d_2_3 = dir3.Dot(dir2);
    u1 = (d_1_2 * d_2_3 - dir3.Dot(dir1) * d_2_2) / denom;
    u2 = (u1 * d_1_2 + d_2_3) / d_2_2;
    return true;
}

// The rotation that takes the first axis (x1, y1, z1) onto the second (x2, y2, z2), GLU's quaternion extension. Nothing
// calls it: the linker drops its copy.
void __stdcall gluQuatSetFromAx_EXT(float x1, float y1, float z1, float x2, float y2, float z2, S_quat *q)
{
    float dot = x1 * x2 + y1 * y2 + z1 * z2;
    if (dot > 0.99999f) {
        q->s = q->v.x = q->v.y = q->v.z = 0.0f;
        return;
    }
    if (dot < -0.99999f) {
        float cx = 0.0f;
        float cy = x1;
        float cz = -y1;
        if ((float)sqrt(cz * cz + cy * cy) < 0.000001f) {
            cx = -z1;
            cy = 0.0f;
            cz = x1;
        }
        float f = (float)(1.0 / sqrt(cz * cz + cy * cy + cx * cx));
        q->s = 0.0f;
        q->v.x = cx * f;
        q->v.y = f * cy;
        q->v.z = f * cz;
        return;
    }
    float cx = y1 * z2 - z1 * y2;
    float cy = z1 * x2 - x1 * z2;
    float cz = x1 * y2 - y1 * x2;
    float f = (float)(1.0 / sqrt(cz * cz + cy * cy + cx * cx));
    float s2 = (float)sqrt((1.0f - dot) * 0.5f);
    q->v.x = f * cx * s2;
    q->v.y = f * cy * s2;
    q->v.z = f * cz * s2;
    q->s = (float)sqrt((dot + 1.0f) * 0.5f);
}
