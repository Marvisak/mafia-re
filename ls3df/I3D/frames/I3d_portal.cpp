// The portals (PS2 I3d_portal.cpp), at 0x10041800-0x10045930 in the original: I3D_portal in PS2's order from its
// constructor, with the PC's SetOn and IsOn after AddToSceneRing, then the walk through the portals: CTP_VFnormals'
// empty $E, CTP_EnumProcFirst and CTP_EnumProc, the header's zero vector's $E (0x100437d0, where ours comes too),
// CullThruPortal, ParsePortal, ParsePortalsInSector, UpdatePortalInterconnection, ProcessPortals and LoadImage. Names
// are PS2's unless noted.
// - PS2's Duplicate isn't on PC. CullThruPortal_First, ParsePortalsInSector_Begin and ReportBadPortals have no copy of
//   their own: VC6 inlines them everywhere.
// - The enum procs' tests of a frame's sphere against the side planes, and of its box against those planes it crosses,
//   are inline assembly: the bits pass through memory at each block's ends (stored, then loaded again into the register
//   the next statement tests), the blocks pop the x87 stack with fcompp, both functions have an ebp frame, and the Xbox
//   build has the blocks byte for byte (with a push and pop of ebx around the first).
//
// Not matching yet:
// - CTP_EnumProcFirst and CullThruPortal: the inline budget of their side planes (S_plane's three-point constructor),
//   CTP_EnumProcFirst's frame and CullThruPortal's corners, see the functions.
#include "I3D/I3D.h"
#include "IGraph/IGraph.h"
#include "rw_data.h"

#include <math.h>

// FUNCTION: LS3DF 0x10041800
// FUNCTION: LS3DF11 0x1003f880
I3D_portal::I3D_portal()
{
    num_verts = 0;
    sector = NULL;
    connect_sector = NULL;
    parse_flags = 0;
    scene = NULL;
    prev_in_scene = NULL;
    next_in_scene = NULL;
    twin = NULL;
    portal_flags = PORTALF_ON;
    range_2 = 0.0f;
    portalVersion++;
}

// It leaves the scene's ring through AddToSceneRing with its own scene, which does nothing: PS2's does the same
// FUNCTION: LS3DF 0x10041850
// FUNCTION: LS3DF11 0x1003f8d0
I3D_portal::~I3D_portal()
{
    portalVersion++;
    AddToSceneRing(scene);
    if (twin) {
        twin->twin = NULL;
        twin = NULL;
    }
}

// Moves the portal from its scene's ring of portals into the other scene's
// FUNCTION: LS3DF 0x10041890
// FUNCTION: LS3DF11 0x1003f910
void I3D_portal::AddToSceneRing(I3D_scene *new_scene)
{
    if (scene == new_scene)
        return;
    if (scene) {
        scene->num_portals--;
        if (scene->portals == this)
            scene->portals = next_in_scene;
        if (prev_in_scene == this)
            scene->portals = NULL;
        else {
            prev_in_scene->next_in_scene = next_in_scene;
            next_in_scene->prev_in_scene = prev_in_scene;
        }
    }
    scene = new_scene;
    if (!scene)
        return;
    if (!scene->portals) {
        prev_in_scene = this;
        next_in_scene = this;
        scene->portals = this;
    } else {
        scene->portals->prev_in_scene->next_in_scene = this;
        prev_in_scene = scene->portals->prev_in_scene;
        next_in_scene = scene->portals;
        scene->portals->prev_in_scene = this;
    }
    scene->num_portals++;
}

// FUNCTION: LS3DF 0x10041980
// FUNCTION: LS3DF11 0x1003fa00
void I3D_portal::SetOn(bool on)
{
    if (on)
        portal_flags |= PORTALF_ON;
    else
        portal_flags &= ~PORTALF_ON;
    if (twin) {
        if (on)
            twin->portal_flags |= PORTALF_ON;
        else
            twin->portal_flags &= ~PORTALF_ON;
    }
}

// FUNCTION: LS3DF 0x100419d0
// FUNCTION: LS3DF11 0x1003fa50
bool I3D_portal::IsOn() const
{
    return portal_flags & PORTALF_ON;
}

// The vertices in world space, the box's center and the sphere around it, and the plane (its normal out of the sector),
// through S_plane's three-point constructor: the original's normal and d are one temporary, copied into the member.
// FUNCTION: LS3DF 0x100419e0
// FUNCTION: LS3DF11 0x1003fa60
void I3D_portal::UpdatePortal()
{
    S_vector bmin(1e6f, 1e6f, 1e6f);
    S_vector bmax(-1e6f, -1e6f, -1e6f);
    int i = num_verts;
    const S_vector *v = (const S_vector *)verts;
    S_vector *vw = (S_vector *)verts_w;
    const S_matrix &m = sector->GetMatrix();
    while (i--) {
        *vw = *v++ * m;
        if (bmin.x > vw->x)
            bmin.x = vw->x;
        if (bmin.y > vw->y)
            bmin.y = vw->y;
        if (bmin.z > vw->z)
            bmin.z = vw->z;
        if (bmax.x < vw->x)
            bmax.x = vw->x;
        if (bmax.y < vw->y)
            bmax.y = vw->y;
        if (bmax.z < vw->z)
            bmax.z = vw->z;
        vw++;
    }
    center = (bmax + bmin) * .5f;
    radius = (bmax - bmin).Magnitude() / 2.0f;
    plane = S_plane((const S_vector &)verts_w[num_verts - 1], (const S_vector &)verts_w[0],
        (const S_vector &)verts_w[1]);
    if (sector)
        AddToSceneRing(sector->scene);
}

// The walk's state (PS2 names): the side planes of what the camera sees through the portals so far (the first, the
// view's, is the camera's own) and the near and far distances, for the frames in the sector CTP_pSector the walk is in;
// the portal it came through (NULL in the camera's own sector and the scene's other three), the flags of the scene's
// sector it is in (SCTF_BACKDROP, SCTF_NEAR, else 0), and whether the portal is small on the screen or farther than its
// range: the walk then goes on only into the children of the sectors' own hierarchies (CTP_EnumProc). Their .bss order
// is VC6's hash order of these names (tools/bsshash.py); the zero-initialized ones (CTP_pSector, pTopSct,
// SctLookStckStop) follow all the others.
// GLOBAL: LS3DF 0x101b45a4
// GLOBAL: LS3DF11 0x101b16c4
static S_vector CTP_VFnormals[5];

// GLOBAL: LS3DF 0x101b43f0
// GLOBAL: LS3DF11 0x101b1510
static float CTP_VFds[5];

// GLOBAL: LS3DF 0x101b43ec
// GLOBAL: LS3DF11 0x101b150c
static float CTP_Near;

// GLOBAL: LS3DF 0x101b440c
// GLOBAL: LS3DF11 0x101b152c
static float CTP_Far;

// GLOBAL: LS3DF 0x101b4408
// GLOBAL: LS3DF11 0x101b1528
static I3D_portal *CTP_pPortalW;

// GLOBAL: LS3DF 0x101b45a0
// GLOBAL: LS3DF11 0x101b16c0
static uint CTP_SectFlg;

// GLOBAL: LS3DF 0x101b4404
// GLOBAL: LS3DF11 0x101b1524
static bool CTP_PartlyOffPortal;

// Zero-initialized, so after the others in .bss
// GLOBAL: LS3DF 0x101b45e0
// GLOBAL: LS3DF11 0x101b1700
static I3D_sector *CTP_pSector = NULL;

// The camera's clipping planes (H&D Deluxe's names), only the occluders' range test below reads through them
inline const float &I3D_camera::GetNCP() const
{
    return ncp;
}

inline const float &I3D_camera::GetFCP() const
{
    return fcp;
}

// The frames of the sector's hierarchy against the view: their spheres against the near and far distances and the
// side planes, then the boxes of those that cross a side plane against it. A visual in the view goes onto the sector's
// list of visuals to render, clipped where its sphere crosses a plane. Through a portal the frames are only marked here
// (FRMFLAGS_IN_VIEW), and CTP_EnumProc cuts them down to the portal's planes. Then the sector's occluders in the
// camera's own view are marked.
// - The view distance and the portal's clip tests are written out, the side distances go through Dot on the planes,
//   the side tests are > (their jne), and the radius is read from the frame again.
// - The occluders' part is a block of its own: its vectors share the frame with the loop's (pos with cpos, the box with
//   two corners), which `if (root->m_Type != FRAME_SECTOR) return;` before function-scope locals doesn't give. Its
//   view is two local arrays as the camera's, as PS2 builds it: the camera's view plane copied in, then each side plane
//   assigned from a temporary into one plane and copied in. The copies vanish (the arrays hold only VFnormals[0] and
//   VFds[0]; the tests read the plane temporaries). The tests are written out, and the range test, a `>`
//   (test ah, 0x41; jne) around the rest, reads the camera's planes through GetNCP and GetFCP.
// Open:
// - The planes' inline budget. The original inlines GetNormal in all four planes and calls the first plane's first
//   constructor and second operator-, both constructors of the second and third planes and the fourth's second
//   operator- out of line. By C2's rule that takes the range test's two pending inline calls (with no inline call
//   after the planes no budget gives those calls, and Dot in the loop's tests makes too many) and 62 to 208 units
//   more budget at the first plane than ours has: ours also calls the second plane's second operator- out of line.
//   Written out, the side distances give 384 more, too many. With the budget probed into place the code is the
//   original's but for the frame and the first plane's d.
// - The frame: the original's slots are r at -4; d, -r, bits and clip at -8; pos at -0x14, the box at -0x7c and -0x70,
//   d1 to d4 at -0x64, -0xb4, -0xac and -0xb0, the blocks' t at -0xbc, -0xc0, -0xb8 and -0x60, f at -0xc4, root at
//   -0xa8; in the occluders' part cpos at -0x14, c at -0x20, the corners at -0x7c, -0x70, -0x98 and -0xa4, the planes
//   at -0x5c, -0x4c, -0x3c and -0x8c (the fourth's x and y stay on the x87 stack through the loop). Ours has the same
//   slots; the ties come out in another order (d2 to d4 and root, the corners), which C2's density sort gives only
//   from other creation orders.
// - The first plane's d: the original multiplies the normal's x on the x87 stack by cpos.x in place, ours loads cpos.x
//   and pops x afterwards.
// FUNCTION: LS3DF 0x10041df0
// FUNCTION: LS3DF11 0x1003fe70
void CTP_EnumProcFirst(I3D_frame *root)
{
    for (I3D_frame *frm = root->m_pChild; frm; frm = frm->m_pNext) {
        frm->m_FrmFlags &= ~(FRMFLAGS_CLIP | FRMFLAGS_IN_VIEW);
        if ((frm->m_FrmFlags & FRMFLAGS_NO_CULL) || !(frm->m_FrmFlags & FRMFLAGS_ON))
            continue;
        S_vector pos = frm->GetHRBoundVolumeW().bsphere.pos;
        float r = frm->m_HRBoundVolW.bsphere.radius;
        float d = CTP_VFnormals[0].x * pos.x + CTP_VFnormals[0].y * pos.y + CTP_VFnormals[0].z * pos.z + CTP_VFds[0];
        if (frm->GetType() == FRAME_VISUAL) {
            // The sort key: the depth from 10000 behind the view plane, times 1000, never below 0
            float f = d + 10000.0f;
            if (f < 0.0f)
                ((I3D_object *)frm)->sort_dist = 0.0f;
            else
                ((I3D_object *)frm)->sort_dist = f * 1000.0f;
        }
        if (d + r < CTP_Near)
            continue;
        if (d - CTP_Near <= r)
            frm->m_FrmFlags |= FRMFLAGS_CLIP;
        if (d - r > CTP_Far)
            continue;
        if (CTP_Far - d <= r)
            frm->m_FrmFlags |= FRMFLAGS_CLIP;
        if (!CTP_pPortalW) {
            float d1 = CTP_VFnormals[1].Dot(pos) + CTP_VFds[1];
            if (!(d1 > -r))
                continue;
            float d2 = CTP_VFnormals[2].Dot(pos) + CTP_VFds[2];
            if (!(d2 > -r))
                continue;
            float d3 = CTP_VFnormals[3].Dot(pos) + CTP_VFds[3];
            if (!(d3 > -r))
                continue;
            float d4 = CTP_VFnormals[4].Dot(pos) + CTP_VFds[4];
            if (!(d4 > -r))
                continue;
            bool visible = false;
            {
                // The planes the sphere crosses
                uint bits = 0;
                __asm {
                    fld r
                    fcom d1
                    mov ebx, bits
                    fnstsw ax
                    test ah, 0x41
                    jnz f_b1
                    or ebx, 1
                f_b1:
                    fcom d2
                    fnstsw ax
                    test ah, 0x41
                    jnz f_b2
                    or ebx, 2
                f_b2:
                    fcom d3
                    fnstsw ax
                    test ah, 0x41
                    jnz f_b3
                    or ebx, 4
                f_b3:
                    fcom d4
                    fnstsw ax
                    test ah, 0x41
                    jnz f_b4
                    or ebx, 8
                f_b4:
                    fstp st(0)
                    mov bits, ebx
                }
                if (bits) {
                    // A plane the box's corners are all behind hides the frame; one the box reaches in front of is
                    // cleared
                    S_vector bmin = frm->GetHRBoundVolumeW().bbox.min;
                    S_vector bmax = frm->GetHRBoundVolumeW().bbox.max;
                    if (bits & 1) {
                        float t;
                        __asm {
                            fld dword ptr CTP_VFnormals[12]
                            fmul bmin.x
                            fld dword ptr CTP_VFnormals[16]
                            fmul bmin.y
                            fld dword ptr CTP_VFnormals[20]
                            fmul bmin.z
                            fld dword ptr CTP_VFds[4]
                            fadd st, st(3)
                            fadd st, st(2)
                            fadd st, st(1)
                            fst t
                            mov eax, t
                            cmp eax, 0x80000000
                            jbe f_p1_3
                            fld dword ptr CTP_VFnormals[20]
                            fmul bmax.z
                            fsub st, st(2)
                            fxch st(1)
                            fadd st, st(1)
                            fst t
                            mov eax, t
                            cmp eax, 0x80000000
                            jbe f_p1_2
                            fld dword ptr CTP_VFnormals[16]
                            fmul bmax.y
                            fsub st, st(4)
                            fxch st(1)
                            fadd st, st(1)
                            fst t
                            mov eax, t
                            cmp eax, 0x80000000
                            jbe f_p1_1
                            fsub st, st(2)
                            fst t
                            mov eax, t
                            cmp eax, 0x80000000
                            jbe f_p1_1
                            fld dword ptr CTP_VFnormals[12]
                            fmul bmax.x
                            fsub st, st(6)
                            fxch st(1)
                            fadd st, st(1)
                            fst t
                            mov eax, t
                            cmp eax, 0x80000000
                            jbe f_p1_0
                            fadd st, st(3)
                            fst t
                            mov eax, t
                            cmp eax, 0x80000000
                            jbe f_p1_0
                            fsub st, st(2)
                            fst t
                            mov eax, t
                            cmp eax, 0x80000000
                            jbe f_p1_0
                            fsub st, st(3)
                            fst t
                            mov eax, t
                            cmp eax, 0x80000000
                            jbe f_p1_0
                            fcompp
                            fcompp
                            fcompp
                            fstp st(0)
                            jmp f_p1_done
                        f_p1_0:
                            fstp st(0)
                        f_p1_1:
                            fstp st(0)
                        f_p1_2:
                            fstp st(0)
                        f_p1_3:
                            fcompp
                            fcompp
                            mov edx, bits
                            xor edx, 1
                            mov bits, edx
                        f_p1_done:
                        }
                    }
                    if (bits & 2) {
                        float t;
                        __asm {
                            fld dword ptr CTP_VFnormals[24]
                            fmul bmin.x
                            fld dword ptr CTP_VFnormals[28]
                            fmul bmin.y
                            fld dword ptr CTP_VFnormals[32]
                            fmul bmin.z
                            fld dword ptr CTP_VFds[8]
                            fadd st, st(3)
                            fadd st, st(2)
                            fadd st, st(1)
                            fst t
                            mov eax, t
                            cmp eax, 0x80000000
                            jbe f_p2_3
                            fld dword ptr CTP_VFnormals[32]
                            fmul bmax.z
                            fsub st, st(2)
                            fxch st(1)
                            fadd st, st(1)
                            fst t
                            mov eax, t
                            cmp eax, 0x80000000
                            jbe f_p2_2
                            fld dword ptr CTP_VFnormals[28]
                            fmul bmax.y
                            fsub st, st(4)
                            fxch st(1)
                            fadd st, st(1)
                            fst t
                            mov eax, t
                            cmp eax, 0x80000000
                            jbe f_p2_1
                            fsub st, st(2)
                            fst t
                            mov eax, t
                            cmp eax, 0x80000000
                            jbe f_p2_1
                            fld dword ptr CTP_VFnormals[24]
                            fmul bmax.x
                            fsub st, st(6)
                            fxch st(1)
                            fadd st, st(1)
                            fst t
                            mov eax, t
                            cmp eax, 0x80000000
                            jbe f_p2_0
                            fadd st, st(3)
                            fst t
                            mov eax, t
                            cmp eax, 0x80000000
                            jbe f_p2_0
                            fsub st, st(2)
                            fst t
                            mov eax, t
                            cmp eax, 0x80000000
                            jbe f_p2_0
                            fsub st, st(3)
                            fst t
                            mov eax, t
                            cmp eax, 0x80000000
                            jbe f_p2_0
                            fcompp
                            fcompp
                            fcompp
                            fstp st(0)
                            jmp f_p2_done
                        f_p2_0:
                            fstp st(0)
                        f_p2_1:
                            fstp st(0)
                        f_p2_2:
                            fstp st(0)
                        f_p2_3:
                            fcompp
                            fcompp
                            mov edx, bits
                            xor edx, 2
                            mov bits, edx
                        f_p2_done:
                        }
                    }
                    if (bits & 4) {
                        float t;
                        __asm {
                            fld dword ptr CTP_VFnormals[36]
                            fmul bmin.x
                            fld dword ptr CTP_VFnormals[40]
                            fmul bmin.y
                            fld dword ptr CTP_VFnormals[44]
                            fmul bmin.z
                            fld dword ptr CTP_VFds[12]
                            fadd st, st(3)
                            fadd st, st(2)
                            fadd st, st(1)
                            fst t
                            mov eax, t
                            cmp eax, 0x80000000
                            jbe f_p3_3
                            fld dword ptr CTP_VFnormals[44]
                            fmul bmax.z
                            fsub st, st(2)
                            fxch st(1)
                            fadd st, st(1)
                            fst t
                            mov eax, t
                            cmp eax, 0x80000000
                            jbe f_p3_2
                            fld dword ptr CTP_VFnormals[40]
                            fmul bmax.y
                            fsub st, st(4)
                            fxch st(1)
                            fadd st, st(1)
                            fst t
                            mov eax, t
                            cmp eax, 0x80000000
                            jbe f_p3_1
                            fsub st, st(2)
                            fst t
                            mov eax, t
                            cmp eax, 0x80000000
                            jbe f_p3_1
                            fld dword ptr CTP_VFnormals[36]
                            fmul bmax.x
                            fsub st, st(6)
                            fxch st(1)
                            fadd st, st(1)
                            fst t
                            mov eax, t
                            cmp eax, 0x80000000
                            jbe f_p3_0
                            fadd st, st(3)
                            fst t
                            mov eax, t
                            cmp eax, 0x80000000
                            jbe f_p3_0
                            fsub st, st(2)
                            fst t
                            mov eax, t
                            cmp eax, 0x80000000
                            jbe f_p3_0
                            fsub st, st(3)
                            fst t
                            mov eax, t
                            cmp eax, 0x80000000
                            jbe f_p3_0
                            fcompp
                            fcompp
                            fcompp
                            fstp st(0)
                            jmp f_p3_done
                        f_p3_0:
                            fstp st(0)
                        f_p3_1:
                            fstp st(0)
                        f_p3_2:
                            fstp st(0)
                        f_p3_3:
                            fcompp
                            fcompp
                            mov edx, bits
                            xor edx, 4
                            mov bits, edx
                        f_p3_done:
                        }
                    }
                    if (bits & 8) {
                        float t;
                        __asm {
                            fld dword ptr CTP_VFnormals[48]
                            fmul bmin.x
                            fld dword ptr CTP_VFnormals[52]
                            fmul bmin.y
                            fld dword ptr CTP_VFnormals[56]
                            fmul bmin.z
                            fld dword ptr CTP_VFds[16]
                            fadd st, st(3)
                            fadd st, st(2)
                            fadd st, st(1)
                            fst t
                            mov eax, t
                            cmp eax, 0x80000000
                            jbe f_p4_3
                            fld dword ptr CTP_VFnormals[56]
                            fmul bmax.z
                            fsub st, st(2)
                            fxch st(1)
                            fadd st, st(1)
                            fst t
                            mov eax, t
                            cmp eax, 0x80000000
                            jbe f_p4_2
                            fld dword ptr CTP_VFnormals[52]
                            fmul bmax.y
                            fsub st, st(4)
                            fxch st(1)
                            fadd st, st(1)
                            fst t
                            mov eax, t
                            cmp eax, 0x80000000
                            jbe f_p4_1
                            fsub st, st(2)
                            fst t
                            mov eax, t
                            cmp eax, 0x80000000
                            jbe f_p4_1
                            fld dword ptr CTP_VFnormals[48]
                            fmul bmax.x
                            fsub st, st(6)
                            fxch st(1)
                            fadd st, st(1)
                            fst t
                            mov eax, t
                            cmp eax, 0x80000000
                            jbe f_p4_0
                            fadd st, st(3)
                            fst t
                            mov eax, t
                            cmp eax, 0x80000000
                            jbe f_p4_0
                            fsub st, st(2)
                            fst t
                            mov eax, t
                            cmp eax, 0x80000000
                            jbe f_p4_0
                            fsub st, st(3)
                            fst t
                            mov eax, t
                            cmp eax, 0x80000000
                            jbe f_p4_0
                            fcompp
                            fcompp
                            fcompp
                            fstp st(0)
                            jmp f_p4_done
                        f_p4_0:
                            fstp st(0)
                        f_p4_1:
                            fstp st(0)
                        f_p4_2:
                            fstp st(0)
                        f_p4_3:
                            fcompp
                            fcompp
                            mov edx, bits
                            xor edx, 8
                            mov bits, edx
                        f_p4_done:
                        }
                    }
                    if (!bits)
                        visible = true;
                } else
                    visible = true;
            }
            if (!visible)
                continue;
            // Clipped where the sphere crosses a side plane: the portal's, through a portal
            uint clip = 0;
            if (!CTP_pPortalW) {
                float f;
                __asm {
                    fld r
                    fcom d1
                    mov ebx, clip
                    fnstsw ax
                    test ah, 0x41
                    jnz f_c1
                    or ebx, FRMFLAGS_CLIP
                f_c1:
                    fcom d2
                    fnstsw ax
                    test ah, 0x41
                    jnz f_c2
                    or ebx, FRMFLAGS_CLIP
                f_c2:
                    fcom d3
                    fnstsw ax
                    test ah, 0x41
                    jnz f_c3
                    or ebx, FRMFLAGS_CLIP
                f_c3:
                    fcom d4
                    fnstsw ax
                    test ah, 0x41
                    jnz f_c4
                    or ebx, FRMFLAGS_CLIP
                f_c4:
                    fstp f
                    mov clip, ebx
                }
            } else {
                // The camera's planes, read past its arrays: VFnormals[5], [10], [15], [20], VFds[5] to VFds[20]
                // (PS2 reads the same elements): a pointer to the array where a pointer to its elements was meant. A
                // switch: the compares come in value order, the default case's code first.
                const D3DVECTOR (*vfn)[5];
                const float (*vfd)[5];
                switch (CTP_SectFlg) {
                case SCTF_BACKDROP:
                    vfn = &pCurrentCamera->bd_VFnormals;
                    vfd = &pCurrentCamera->bd_VFds;
                    break;
                case SCTF_NEAR:
                    vfn = &pCurrentCamera->near_VFnormals;
                    vfd = &pCurrentCamera->near_VFds;
                    break;
                default:
                    vfn = &pCurrentCamera->VFnormals;
                    vfd = &pCurrentCamera->VFds;
                }
                if (pos.x * (*vfn[1]).x + pos.y * (*vfn[1]).y + pos.z * (*vfn[1]).z + *vfd[1] < r)
                    clip = FRMFLAGS_CLIP;
                if (pos.x * (*vfn[2]).x + pos.y * (*vfn[2]).y + pos.z * (*vfn[2]).z + *vfd[2] < r)
                    clip |= FRMFLAGS_CLIP;
                if (pos.x * (*vfn[3]).x + pos.y * (*vfn[3]).y + pos.z * (*vfn[3]).z + *vfd[3] < r)
                    clip |= FRMFLAGS_CLIP;
                if (pos.x * (*vfn[4]).x + pos.y * (*vfn[4]).y + pos.z * (*vfn[4]).z + *vfd[4] < r)
                    clip |= FRMFLAGS_CLIP;
            }
            frm->m_FrmFlags |= clip;
            frm->m_RenderNumber = RenderNumber;
            if (frm->GetType() == FRAME_VISUAL) {
                CTP_pSector->last_visual->m_pNextVisual = (I3D_visual *)frm;
                frm->m_pNextVisual = NULL;
                CTP_pSector->last_visual = frm;
            }
        } else
            frm->m_FrmFlags |= FRMFLAGS_IN_VIEW;
        if (frm->m_pChild)
            CTP_EnumProcFirst(frm);
    }
    if (root->m_Type == FRAME_SECTOR) {
        // The sector's occluders in front of the camera, between its planes and the corners of the near plane (the
        // camera's own view, through any portal)
        float x = pCurrentCamera->ncp_x * 100.0f;
        float y = pCurrentCamera->ncp_y * 100.0f;
        float z = pCurrentCamera->ncp * 100.0f;
        S_vector p0 = S_vector(-x, y, z) * pCurrentCamera->view_inv;
        S_vector p1 = S_vector(-x, -y, z) * pCurrentCamera->view_inv;
        S_vector p2 = S_vector(x, y, z) * pCurrentCamera->view_inv;
        S_vector p3 = S_vector(x, -y, z) * pCurrentCamera->view_inv;
        S_vector cpos = pCurrentCamera->GetWorldPos();
        D3DVECTOR VFnormals[5];
        float VFds[5];
        VFnormals[0] = pCurrentCamera->VFnormals[0];
        VFds[0] = pCurrentCamera->VFds[0];
        S_plane pl;
        pl = S_plane(cpos, p0, p1);
        VFnormals[1] = (const D3DVECTOR &)pl.normal;
        VFds[1] = pl.d;
        pl = S_plane(cpos, p3, p2);
        VFnormals[2] = (const D3DVECTOR &)pl.normal;
        VFds[2] = pl.d;
        pl = S_plane(cpos, p2, p0);
        VFnormals[3] = (const D3DVECTOR &)pl.normal;
        VFds[3] = pl.d;
        pl = S_plane(cpos, p1, p3);
        VFnormals[4] = (const D3DVECTOR &)pl.normal;
        VFds[4] = pl.d;
        for (I3D_occluder *o = ((I3D_sector *)root)->occluders; o; o = o->next_in_sector) {
            S_vector c = o->center;
            o->dist = VFnormals[0].x * c.x + VFnormals[0].y * c.y + VFnormals[0].z * c.z + VFds[0];
            if (o->dist + o->radius > pCurrentCamera->GetNCP() && o->dist - o->radius < pCurrentCamera->GetFCP()) {
                float nr = -o->radius;
                if (VFnormals[1].x * c.x + VFnormals[1].y * c.y + VFnormals[1].z * c.z + VFds[1] > nr &&
                    VFnormals[2].x * c.x + VFnormals[2].y * c.y + VFnormals[2].z * c.z + VFds[2] > nr &&
                    VFnormals[3].x * c.x + VFnormals[3].y * c.y + VFnormals[3].z * c.z + VFds[3] > nr &&
                    VFnormals[4].x * c.x + VFnormals[4].y * c.y + VFnormals[4].z * c.z + VFds[4] > nr)
                    o->m_FrmFlags |= FRMFLAGS_IN_VIEW;
            }
        }
    }
}

// The frames CTP_EnumProcFirst marked, against the portal's side planes, the same way. Those already rendered this
// frame are only walked through. Through a portal that is small on the screen or out of its range, only the children
// of the frames the sectors' own hierarchies hold are walked.
// FUNCTION: LS3DF 0x10043000
// FUNCTION: LS3DF11 0x10041080
void CTP_EnumProc(I3D_frame *root)
{
    if (!CTP_pPortalW)
        return;
    for (I3D_frame *frm = root->m_pChild; frm; frm = frm->m_pNext) {
        if (frm->m_RenderNumber != RenderNumber) {
            if (!(frm->m_FrmFlags & FRMFLAGS_IN_VIEW))
                continue;
            S_vector pos = frm->GetHRBoundVolumeW().bsphere.pos;
            float r = frm->m_HRBoundVolW.bsphere.radius;
            float d1 = CTP_VFnormals[1].x * pos.x + CTP_VFnormals[1].y * pos.y + CTP_VFnormals[1].z * pos.z +
                CTP_VFds[1];
            if (!(d1 > -r))
                continue;
            float d2 = CTP_VFnormals[2].x * pos.x + CTP_VFnormals[2].y * pos.y + CTP_VFnormals[2].z * pos.z +
                CTP_VFds[2];
            if (!(d2 > -r))
                continue;
            float d3 = CTP_VFnormals[3].x * pos.x + CTP_VFnormals[3].y * pos.y + CTP_VFnormals[3].z * pos.z +
                CTP_VFds[3];
            if (!(d3 > -r))
                continue;
            float d4 = CTP_VFnormals[4].x * pos.x + CTP_VFnormals[4].y * pos.y + CTP_VFnormals[4].z * pos.z +
                CTP_VFds[4];
            if (!(d4 > -r))
                continue;
            float f;
            bool visible = false;
            {
                uint bits = 0;
                __asm {
                    fld r
                    fcom d1
                    mov ebx, bits
                    fnstsw ax
                    test ah, 0x41
                    jnz b1
                    or ebx, 1
                b1:
                    fcom d2
                    fnstsw ax
                    test ah, 0x41
                    jnz b2
                    or ebx, 2
                b2:
                    fcom d3
                    fnstsw ax
                    test ah, 0x41
                    jnz b3
                    or ebx, 4
                b3:
                    fcom d4
                    fnstsw ax
                    test ah, 0x41
                    jnz b4
                    or ebx, 8
                b4:
                    fstp f
                    mov bits, ebx
                }
                if (bits) {
                    S_vector bmin = frm->GetHRBoundVolumeW().bbox.min;
                    S_vector bmax = frm->GetHRBoundVolumeW().bbox.max;
                    if (bits & 1) {
                        float t;
                        __asm {
                            fld dword ptr CTP_VFnormals[12]
                            fmul bmin.x
                            fld dword ptr CTP_VFnormals[16]
                            fmul bmin.y
                            fld dword ptr CTP_VFnormals[20]
                            fmul bmin.z
                            fld dword ptr CTP_VFds[4]
                            fadd st, st(3)
                            fadd st, st(2)
                            fadd st, st(1)
                            fst t
                            mov eax, t
                            cmp eax, 0x80000000
                            jbe p1_3
                            fld dword ptr CTP_VFnormals[20]
                            fmul bmax.z
                            fsub st, st(2)
                            fxch st(1)
                            fadd st, st(1)
                            fst t
                            mov eax, t
                            cmp eax, 0x80000000
                            jbe p1_2
                            fld dword ptr CTP_VFnormals[16]
                            fmul bmax.y
                            fsub st, st(4)
                            fxch st(1)
                            fadd st, st(1)
                            fst t
                            mov eax, t
                            cmp eax, 0x80000000
                            jbe p1_1
                            fsub st, st(2)
                            fst t
                            mov eax, t
                            cmp eax, 0x80000000
                            jbe p1_1
                            fld dword ptr CTP_VFnormals[12]
                            fmul bmax.x
                            fsub st, st(6)
                            fxch st(1)
                            fadd st, st(1)
                            fst t
                            mov eax, t
                            cmp eax, 0x80000000
                            jbe p1_0
                            fadd st, st(3)
                            fst t
                            mov eax, t
                            cmp eax, 0x80000000
                            jbe p1_0
                            fsub st, st(2)
                            fst t
                            mov eax, t
                            cmp eax, 0x80000000
                            jbe p1_0
                            fsub st, st(3)
                            fst t
                            mov eax, t
                            cmp eax, 0x80000000
                            jbe p1_0
                            fcompp
                            fcompp
                            fcompp
                            fstp st(0)
                            jmp p1_done
                        p1_0:
                            fstp st(0)
                        p1_1:
                            fstp st(0)
                        p1_2:
                            fstp st(0)
                        p1_3:
                            fcompp
                            fcompp
                            mov edx, bits
                            xor edx, 1
                            mov bits, edx
                        p1_done:
                        }
                    }
                    if (bits & 2) {
                        float t;
                        __asm {
                            fld dword ptr CTP_VFnormals[24]
                            fmul bmin.x
                            fld dword ptr CTP_VFnormals[28]
                            fmul bmin.y
                            fld dword ptr CTP_VFnormals[32]
                            fmul bmin.z
                            fld dword ptr CTP_VFds[8]
                            fadd st, st(3)
                            fadd st, st(2)
                            fadd st, st(1)
                            fst t
                            mov eax, t
                            cmp eax, 0x80000000
                            jbe p2_3
                            fld dword ptr CTP_VFnormals[32]
                            fmul bmax.z
                            fsub st, st(2)
                            fxch st(1)
                            fadd st, st(1)
                            fst t
                            mov eax, t
                            cmp eax, 0x80000000
                            jbe p2_2
                            fld dword ptr CTP_VFnormals[28]
                            fmul bmax.y
                            fsub st, st(4)
                            fxch st(1)
                            fadd st, st(1)
                            fst t
                            mov eax, t
                            cmp eax, 0x80000000
                            jbe p2_1
                            fsub st, st(2)
                            fst t
                            mov eax, t
                            cmp eax, 0x80000000
                            jbe p2_1
                            fld dword ptr CTP_VFnormals[24]
                            fmul bmax.x
                            fsub st, st(6)
                            fxch st(1)
                            fadd st, st(1)
                            fst t
                            mov eax, t
                            cmp eax, 0x80000000
                            jbe p2_0
                            fadd st, st(3)
                            fst t
                            mov eax, t
                            cmp eax, 0x80000000
                            jbe p2_0
                            fsub st, st(2)
                            fst t
                            mov eax, t
                            cmp eax, 0x80000000
                            jbe p2_0
                            fsub st, st(3)
                            fst t
                            mov eax, t
                            cmp eax, 0x80000000
                            jbe p2_0
                            fcompp
                            fcompp
                            fcompp
                            fstp st(0)
                            jmp p2_done
                        p2_0:
                            fstp st(0)
                        p2_1:
                            fstp st(0)
                        p2_2:
                            fstp st(0)
                        p2_3:
                            fcompp
                            fcompp
                            mov edx, bits
                            xor edx, 2
                            mov bits, edx
                        p2_done:
                        }
                    }
                    if (bits & 4) {
                        float t;
                        __asm {
                            fld dword ptr CTP_VFnormals[36]
                            fmul bmin.x
                            fld dword ptr CTP_VFnormals[40]
                            fmul bmin.y
                            fld dword ptr CTP_VFnormals[44]
                            fmul bmin.z
                            fld dword ptr CTP_VFds[12]
                            fadd st, st(3)
                            fadd st, st(2)
                            fadd st, st(1)
                            fst t
                            mov eax, t
                            cmp eax, 0x80000000
                            jbe p3_3
                            fld dword ptr CTP_VFnormals[44]
                            fmul bmax.z
                            fsub st, st(2)
                            fxch st(1)
                            fadd st, st(1)
                            fst t
                            mov eax, t
                            cmp eax, 0x80000000
                            jbe p3_2
                            fld dword ptr CTP_VFnormals[40]
                            fmul bmax.y
                            fsub st, st(4)
                            fxch st(1)
                            fadd st, st(1)
                            fst t
                            mov eax, t
                            cmp eax, 0x80000000
                            jbe p3_1
                            fsub st, st(2)
                            fst t
                            mov eax, t
                            cmp eax, 0x80000000
                            jbe p3_1
                            fld dword ptr CTP_VFnormals[36]
                            fmul bmax.x
                            fsub st, st(6)
                            fxch st(1)
                            fadd st, st(1)
                            fst t
                            mov eax, t
                            cmp eax, 0x80000000
                            jbe p3_0
                            fadd st, st(3)
                            fst t
                            mov eax, t
                            cmp eax, 0x80000000
                            jbe p3_0
                            fsub st, st(2)
                            fst t
                            mov eax, t
                            cmp eax, 0x80000000
                            jbe p3_0
                            fsub st, st(3)
                            fst t
                            mov eax, t
                            cmp eax, 0x80000000
                            jbe p3_0
                            fcompp
                            fcompp
                            fcompp
                            fstp st(0)
                            jmp p3_done
                        p3_0:
                            fstp st(0)
                        p3_1:
                            fstp st(0)
                        p3_2:
                            fstp st(0)
                        p3_3:
                            fcompp
                            fcompp
                            mov edx, bits
                            xor edx, 4
                            mov bits, edx
                        p3_done:
                        }
                    }
                    if (bits & 8) {
                        float t;
                        __asm {
                            fld dword ptr CTP_VFnormals[48]
                            fmul bmin.x
                            fld dword ptr CTP_VFnormals[52]
                            fmul bmin.y
                            fld dword ptr CTP_VFnormals[56]
                            fmul bmin.z
                            fld dword ptr CTP_VFds[16]
                            fadd st, st(3)
                            fadd st, st(2)
                            fadd st, st(1)
                            fst t
                            mov eax, t
                            cmp eax, 0x80000000
                            jbe p4_3
                            fld dword ptr CTP_VFnormals[56]
                            fmul bmax.z
                            fsub st, st(2)
                            fxch st(1)
                            fadd st, st(1)
                            fst t
                            mov eax, t
                            cmp eax, 0x80000000
                            jbe p4_2
                            fld dword ptr CTP_VFnormals[52]
                            fmul bmax.y
                            fsub st, st(4)
                            fxch st(1)
                            fadd st, st(1)
                            fst t
                            mov eax, t
                            cmp eax, 0x80000000
                            jbe p4_1
                            fsub st, st(2)
                            fst t
                            mov eax, t
                            cmp eax, 0x80000000
                            jbe p4_1
                            fld dword ptr CTP_VFnormals[48]
                            fmul bmax.x
                            fsub st, st(6)
                            fxch st(1)
                            fadd st, st(1)
                            fst t
                            mov eax, t
                            cmp eax, 0x80000000
                            jbe p4_0
                            fadd st, st(3)
                            fst t
                            mov eax, t
                            cmp eax, 0x80000000
                            jbe p4_0
                            fsub st, st(2)
                            fst t
                            mov eax, t
                            cmp eax, 0x80000000
                            jbe p4_0
                            fsub st, st(3)
                            fst t
                            mov eax, t
                            cmp eax, 0x80000000
                            jbe p4_0
                            fcompp
                            fcompp
                            fcompp
                            fstp st(0)
                            jmp p4_done
                        p4_0:
                            fstp st(0)
                        p4_1:
                            fstp st(0)
                        p4_2:
                            fstp st(0)
                        p4_3:
                            fcompp
                            fcompp
                            mov edx, bits
                            xor edx, 8
                            mov bits, edx
                        p4_done:
                        }
                    }
                    if (!bits)
                        visible = true;
                } else
                    visible = true;
            }
            if (!visible)
                continue;
            uint clip = 0;
            if (!CTP_pPortalW) {
                __asm {
                    fld r
                    fcom d1
                    mov ebx, clip
                    fnstsw ax
                    test ah, 0x41
                    jnz c1
                    or ebx, FRMFLAGS_CLIP
                c1:
                    fcom d2
                    fnstsw ax
                    test ah, 0x41
                    jnz c2
                    or ebx, FRMFLAGS_CLIP
                c2:
                    fcom d3
                    fnstsw ax
                    test ah, 0x41
                    jnz c3
                    or ebx, FRMFLAGS_CLIP
                c3:
                    fcom d4
                    fnstsw ax
                    test ah, 0x41
                    jnz c4
                    or ebx, FRMFLAGS_CLIP
                c4:
                    fstp f
                    mov clip, ebx
                }
            } else {
                const D3DVECTOR (*vfn)[5];
                const float (*vfd)[5];
                switch (CTP_SectFlg) {
                case SCTF_BACKDROP:
                    vfn = &pCurrentCamera->bd_VFnormals;
                    vfd = &pCurrentCamera->bd_VFds;
                    break;
                case SCTF_NEAR:
                    vfn = &pCurrentCamera->near_VFnormals;
                    vfd = &pCurrentCamera->near_VFds;
                    break;
                default:
                    vfn = &pCurrentCamera->VFnormals;
                    vfd = &pCurrentCamera->VFds;
                }
                if (pos.Dot((const S_vector &)*vfn[1]) + *vfd[1] < r)
                    clip = FRMFLAGS_CLIP;
                if (pos.Dot((const S_vector &)*vfn[2]) + *vfd[2] < r)
                    clip |= FRMFLAGS_CLIP;
                if (pos.Dot((const S_vector &)*vfn[3]) + *vfd[3] < r)
                    clip |= FRMFLAGS_CLIP;
                if (pos.Dot((const S_vector &)*vfn[4]) + *vfd[4] < r)
                    clip |= FRMFLAGS_CLIP;
            }
            frm->m_FrmFlags |= clip;
            frm->m_RenderNumber = RenderNumber;
            if (frm->GetType() == FRAME_VISUAL) {
                CTP_pSector->last_visual->m_pNextVisual = (I3D_visual *)frm;
                frm->m_pNextVisual = NULL;
                CTP_pSector->last_visual = frm;
            }
        }
        if (frm->m_pChild && (!CTP_PartlyOffPortal || (frm->GetParent()->GetType() == FRAME_SECTOR &&
            !(((I3D_sector *)frm->GetParent())->sct_flags & SCTF_FAR_NO_CHILDREN))))
            CTP_EnumProc(frm);
    }
}

// The side planes of what the camera sees, from the camera through the corners of the near plane (scaled out to 100
// times its distance) or, through a portal, of the portal's clip box on it, the near and far distances and the view's
// plane of the sector's projection, then the sector's frames against them. In the backdrop the camera is at the origin.
// The PC computes the corners from the matrix's rows (PS2 multiplies four vectors by the matrix) in inline assembly:
// the plane's center into v0, the six row products kept on the x87 stack, each corner from the center reloaded, v0's
// own last, the products popped with fcompp (VC6's code never pops so). Each branch copies the matrix in both arms of
// its test (VC6 hoists the copy's setup above it) and has its own switch over the projection, whose near and default
// cases VC6 merges across the branches. The side planes are S_planes assigned into one local and copied out: their
// null normals get S_plane::NormalizeNormal's integer -1 and 1 for y and z (Normalize's ternaries store them through
// the x87), and PS2 assigns each from a temporary into one plane.
// FUNCTION: LS3DF 0x100437f0
// FUNCTION: LS3DF11 0x10041870
void CullThruPortal(I3D_frame *frm, I3D_portal *portal, uint flags)
{
    CTP_pPortalW = portal;
    CTP_SectFlg = flags;
    float x = pCurrentCamera->ncp_x * 100.0f;
    float y = pCurrentCamera->ncp_y * 100.0f;
    float z = pCurrentCamera->ncp * 100.0f;
    S_vector v0, v1, v2, v3;
    S_vector cpos;
    if (!portal) {
        S_matrix m;
        if (flags == SCTF_BACKDROP)
            m = pCurrentCamera->m_bd_view_inv;
        else
            m = pCurrentCamera->view_inv;
        // c = m(2) * z + m(3) into v0, a = m(0) * x and b = m(1) * y on the stack (bz on top, ax at the bottom); v1 =
        // c - b - a, v2 = c + b + a, v3 = c - b + a, v0 = c + b - a (z first). The matrix's rows are at 0x10 apart.
        __asm {
            fld dword ptr m[0x20]
            fmul z
            fadd dword ptr m[0x30]
            fstp v0.x
            fld dword ptr m[0x24]
            fmul z
            fadd dword ptr m[0x34]
            fstp v0.y
            fld dword ptr m[0x28]
            fmul z
            fadd dword ptr m[0x38]
            fstp v0.z
            fld dword ptr m[0x00]
            fmul x
            fld dword ptr m[0x04]
            fmul x
            fld dword ptr m[0x08]
            fmul x
            fld dword ptr m[0x10]
            fmul y
            fld dword ptr m[0x14]
            fmul y
            fld dword ptr m[0x18]
            fmul y
            fld v0.x
            fsub st, st(3)
            fsub st, st(6)
            fstp v1.x
            fld v0.y
            fsub st, st(2)
            fsub st, st(5)
            fstp v1.y
            fld v0.z
            fsub st, st(1)
            fsub st, st(4)
            fstp v1.z
            fld v0.x
            fadd st, st(3)
            fadd st, st(6)
            fstp v2.x
            fld v0.y
            fadd st, st(2)
            fadd st, st(5)
            fstp v2.y
            fld v0.z
            fadd st, st(1)
            fadd st, st(4)
            fstp v2.z
            fld v0.x
            fsub st, st(3)
            fadd st, st(6)
            fstp v3.x
            fld v0.y
            fsub st, st(2)
            fadd st, st(5)
            fstp v3.y
            fld v0.z
            fsub st, st(1)
            fadd st, st(4)
            fstp v3.z
            fld v0.z
            fxch st(1)
            faddp st(1), st
            fsub st, st(3)
            fstp v0.z
            fld v0.y
            fxch st(1)
            faddp st(1), st
            fsub st, st(3)
            fstp v0.y
            fld v0.x
            fxch st(1)
            faddp st(1), st
            fsub st, st(3)
            fstp v0.x
            fcompp
            fstp st
        }
        switch (flags) {
        case SCTF_BACKDROP:
            cpos = S_vector(0.0f, 0.0f, 0.0f);
            CTP_VFnormals[0] = (const S_vector &)pCurrentCamera->bd_VFnormals[0];
            CTP_VFds[0] = pCurrentCamera->bd_VFds[0];
            CTP_Near = ((I3D_sector *)frm)->scene->backdrop_ncp;
            CTP_Far = ((I3D_sector *)frm)->scene->backdrop_fcp;
            break;
        case SCTF_NEAR:
            cpos = pCurrentCamera->GetWorldPos();
            CTP_VFnormals[0] = (const S_vector &)pCurrentCamera->near_VFnormals[0];
            CTP_VFds[0] = pCurrentCamera->near_VFds[0];
            CTP_Near = pCurrentCamera->near_ncp;
            CTP_Far = pCurrentCamera->near_fcp;
            break;
        default:
            cpos = pCurrentCamera->GetWorldPos();
            CTP_VFnormals[0] = (const S_vector &)pCurrentCamera->VFnormals[0];
            CTP_VFds[0] = pCurrentCamera->VFds[0];
            CTP_Near = pCurrentCamera->GetNCP();
            CTP_Far = pCurrentCamera->GetFCP();
        }
    } else {
        // A portal of a few pixels (under 10 each way, 2 / width being one in the -1 to 1 box) lets the walk go on only
        // into the sectors' own frames
        if (portal->clip_max.x - portal->clip_min.x < 10.0f * (2.0f / pGlobalIGraph->Scrn_sx()) &&
            portal->clip_max.y - portal->clip_min.y < 10.0f * (2.0f / pGlobalIGraph->Scrn_sy()))
            CTP_PartlyOffPortal = true;
        S_matrix m;
        if (flags == SCTF_BACKDROP)
            m = pCurrentCamera->m_bd_view_inv;
        else
            m = pCurrentCamera->view_inv;
        float x0 = portal->clip_min.x, y0 = portal->clip_min.y;
        float x1 = portal->clip_max.x, y1 = portal->clip_max.y;
        // c, a and b as above; v1 = c + y0 * b + x0 * a, v2 = c + y1 * b + x1 * a, v3 = c + y0 * b + x1 * a, v0 = c + y1
        // * b + x0 * a (z first)
        __asm {
            fld dword ptr m[0x20]
            fmul z
            fadd dword ptr m[0x30]
            fstp v0.x
            fld dword ptr m[0x24]
            fmul z
            fadd dword ptr m[0x34]
            fstp v0.y
            fld dword ptr m[0x28]
            fmul z
            fadd dword ptr m[0x38]
            fstp v0.z
            fld dword ptr m[0x00]
            fmul x
            fld dword ptr m[0x04]
            fmul x
            fld dword ptr m[0x08]
            fmul x
            fld dword ptr m[0x10]
            fmul y
            fld dword ptr m[0x14]
            fmul y
            fld dword ptr m[0x18]
            fmul y
            fld v0.x
            fld y0
            fmul st, st(4)
            faddp st(1), st
            fld x0
            fmul st, st(7)
            faddp st(1), st
            fstp v1.x
            fld v0.y
            fld y0
            fmul st, st(3)
            faddp st(1), st
            fld x0
            fmul st, st(6)
            faddp st(1), st
            fstp v1.y
            fld v0.z
            fld y0
            fmul st, st(2)
            faddp st(1), st
            fld x0
            fmul st, st(5)
            faddp st(1), st
            fstp v1.z
            fld v0.x
            fld y1
            fmul st, st(4)
            faddp st(1), st
            fld x1
            fmul st, st(7)
            faddp st(1), st
            fstp v2.x
            fld v0.y
            fld y1
            fmul st, st(3)
            faddp st(1), st
            fld x1
            fmul st, st(6)
            faddp st(1), st
            fstp v2.y
            fld v0.z
            fld y1
            fmul st, st(2)
            faddp st(1), st
            fld x1
            fmul st, st(5)
            faddp st(1), st
            fstp v2.z
            fld v0.x
            fld y0
            fmul st, st(4)
            faddp st(1), st
            fld x1
            fmul st, st(7)
            faddp st(1), st
            fstp v3.x
            fld v0.y
            fld y0
            fmul st, st(3)
            faddp st(1), st
            fld x1
            fmul st, st(6)
            faddp st(1), st
            fstp v3.y
            fld v0.z
            fld y0
            fmul st, st(2)
            faddp st(1), st
            fld x1
            fmul st, st(5)
            faddp st(1), st
            fstp v3.z
            fld v0.z
            fld y1
            fmul st, st(2)
            faddp st(1), st
            fld x0
            fmul st, st(5)
            faddp st(1), st
            fstp v0.z
            fld v0.y
            fld y1
            fmul st, st(3)
            faddp st(1), st
            fld x0
            fmul st, st(6)
            faddp st(1), st
            fstp v0.y
            fld v0.x
            fld y1
            fmul st, st(4)
            faddp st(1), st
            fld x0
            fmul st, st(7)
            faddp st(1), st
            fstp v0.x
            fcompp
            fcompp
            fcompp
        }
        switch (flags) {
        case SCTF_BACKDROP:
            cpos = S_vector(0.0f, 0.0f, 0.0f);
            CTP_VFnormals[0] = (const S_vector &)pCurrentCamera->bd_VFnormals[0];
            CTP_VFds[0] = pCurrentCamera->bd_VFds[0];
            CTP_Near = ((I3D_sector *)frm)->scene->backdrop_ncp;
            CTP_Far = ((I3D_sector *)frm)->scene->backdrop_fcp;
            break;
        case SCTF_NEAR:
            cpos = pCurrentCamera->GetWorldPos();
            CTP_VFnormals[0] = (const S_vector &)pCurrentCamera->near_VFnormals[0];
            CTP_VFds[0] = pCurrentCamera->near_VFds[0];
            CTP_Near = pCurrentCamera->near_ncp;
            CTP_Far = pCurrentCamera->near_fcp;
            break;
        default:
            cpos = pCurrentCamera->GetWorldPos();
            CTP_VFnormals[0] = (const S_vector &)pCurrentCamera->VFnormals[0];
            CTP_VFds[0] = pCurrentCamera->VFds[0];
            CTP_Near = pCurrentCamera->GetNCP();
            CTP_Far = pCurrentCamera->GetFCP();
        }
    }
    // The side planes through the camera, each assigned from a temporary into one plane (PS2 too)
    S_plane pl;
    pl = S_plane(cpos, v0, v1);
    CTP_VFnormals[1] = pl.normal;
    CTP_VFds[1] = pl.d;
    pl = S_plane(cpos, v3, v2);
    CTP_VFnormals[2] = pl.normal;
    CTP_VFds[2] = pl.d;
    pl = S_plane(cpos, v2, v0);
    CTP_VFnormals[3] = pl.normal;
    CTP_VFds[3] = pl.d;
    pl = S_plane(cpos, v1, v3);
    CTP_VFnormals[4] = pl.normal;
    CTP_VFds[4] = pl.d;
    I3D_sector *sct = (I3D_sector *)frm;
    if (!(sct->sct_flags & SCTF_CULLED)) {
        CTP_EnumProcFirst(frm);
        sct->sct_flags |= SCTF_CULLED;
    }
    CTP_EnumProc(frm);
}

// The first culling of a sector this frame: its list of visuals starts empty
void CullThruPortal_First(I3D_frame *frm, I3D_portal *portal, uint flags)
{
    CTP_pSector = (I3D_sector *)frm;
    CTP_pSector->last_visual = frm;
    CullThruPortal(frm, portal, flags);
}

void ParsePortalsInSector(I3D_sector *sct, I3D_portal *p);

// The walk's screen box, -1 to 1, with a margin: a portal that reaches an edge, or the whole screen, gets this (the
// name is a guess)
#define PORTAL_CLIP_EDGE 1.01f

// The portal's box on the screen, cut down to the parent's clip box, then the walk on through it into the sector it
// leads to (out of, for a portal into the sector the walk is in). A portal partly behind the camera reaches the
// screen's edges on the sides where its edges cross behind it; one all behind is skipped; one through the camera's
// plane (a vertex at w = 0) is the whole screen.
// - The whole screen is written out at each of its three exits (w = 0, ERROR 1, ERROR 2), as PS2 has them.
// - The edges are a vertex copied and the other subtracted in place (operator-=; their z is dead), with q stepped back
//   and forth around the neighbour (PS2 too, the original's sub ecx, 0xc ... add ecx, 0xc), the wrap test and the loops
//   read the count from the portal (PS2 too: a local count moves it into another register), and the parent's clip box
//   is applied by if/else statements (windows.h's min and max load both operands onto the x87 stack).
// FUNCTION: LS3DF 0x10044600
// FUNCTION: LS3DF11 0x10042680
void ParsePortal(I3D_portal *parent, I3D_portal *p, bool in)
{
    S_vector pv[16];
    I3D_sector *sct;
    if (in)
        sct = p->sector;
    else
        sct = p->connect_sector;
    const S_vector *v = (const S_vector *)p->verts_w;
    int n = p->num_verts;
    S_vector *pp = pv;
    if (p->parse_flags & PORTALPF_SOME_BEHIND)
        p->parse_flags ^= PORTALPF_SOME_BEHIND;
    p->parse_flags |= PORTALPF_ALL_BEHIND;
    while (n--) {
        const S_matrix &m = *pViewProjMatrix;
        float w = m.m[0][3] * v->x + m.m[1][3] * v->y + m.m[2][3] * v->z + m.m[3][3];
        if (w == 0.0f) {
            p->clip_min = S_vector(-PORTAL_CLIP_EDGE, -PORTAL_CLIP_EDGE, 0.0f);
            p->clip_max = S_vector(PORTAL_CLIP_EDGE, PORTAL_CLIP_EDGE, 0.0f);
            ParsePortalsInSector(sct, p);
            return;
        }
        if (w < 0.0f)
            p->parse_flags |= PORTALPF_SOME_BEHIND;
        else if (p->parse_flags & PORTALPF_ALL_BEHIND)
            p->parse_flags ^= PORTALPF_ALL_BEHIND;
        float rw = 1.0f / w;
        *pp = (*v++ * *pViewProjMatrix) * rw;
        pp->z = w;
        pp++;
    }
    if (p->parse_flags & PORTALPF_ALL_BEHIND)
        return;
    if (p->parse_flags & PORTALPF_SOME_BEHIND) {
        // The vertices twice, for the walk around from the first behind the camera. Each loop's count is read from
        // the portal (PS2 too).
        int i = p->num_verts;
        const S_vector *src = pv;
        S_vector *dst = pv + i;
        while (i--)
            *dst++ = *src++;
        S_vector *q = pv;
        i = p->num_verts;
        while (i--) {
            if (!(q->z > 0.0f))
                break;
            q++;
        }
        if (q->z > 0.0f) {
            dbgPrintf("!! ParsePortal ERROR 1 !!");
            p->clip_min = S_vector(-PORTAL_CLIP_EDGE, -PORTAL_CLIP_EDGE, 0.0f);
            p->clip_max = S_vector(PORTAL_CLIP_EDGE, PORTAL_CLIP_EDGE, 0.0f);
            ParsePortalsInSector(sct, p);
            return;
        }
        i = p->num_verts;
        while (i--) {
            if (!(q->z <= 0.0f))
                break;
            q++;
        }
        if (q->z <= 0.0f) {
            dbgPrintf("!! ParsePortal ERROR 2 !!");
            p->clip_min = S_vector(-PORTAL_CLIP_EDGE, -PORTAL_CLIP_EDGE, 0.0f);
            p->clip_max = S_vector(PORTAL_CLIP_EDGE, PORTAL_CLIP_EDGE, 0.0f);
            ParsePortalsInSector(sct, p);
            return;
        }
        // The vertices in front, from the first after those behind: the edges into and out of them cross behind
        S_vector d1 = *q;
        q--;
        d1 -= *q;
        q++;
        // Never true: q against itself plus the count, as the original (cmp q, q + n * 12) and PS2 compare it, where
        // pv + num_verts was meant; the vertices twice make the wrap unneeded.
        if (q >= q + p->num_verts)
            q -= p->num_verts;
        p->rect_min = *q;
        p->rect_max = *q;
        while (q->z > 0.0f) {
            if (p->rect_min.x > q->x)
                p->rect_min.x = q->x;
            if (p->rect_min.y > q->y)
                p->rect_min.y = q->y;
            if (p->rect_max.x < q->x)
                p->rect_max.x = q->x;
            if (p->rect_max.y < q->y)
                p->rect_max.y = q->y;
            q++;
        }
        q--;
        S_vector d2 = *q;
        q++;
        d2 -= *q;
        if (d1.x >= 0.0f || d2.x >= 0.0f)
            p->rect_max.x = PORTAL_CLIP_EDGE;
        if (d1.x <= 0.0f || d2.x <= 0.0f)
            p->rect_min.x = -PORTAL_CLIP_EDGE;
        if (d1.y >= 0.0f || d2.y >= 0.0f)
            p->rect_max.y = PORTAL_CLIP_EDGE;
        if (d1.y <= 0.0f || d2.y <= 0.0f)
            p->rect_min.y = -PORTAL_CLIP_EDGE;
    } else {
        int i = p->num_verts - 1;
        p->rect_min = pv[0];
        p->rect_max = pv[0];
        const S_vector *q = pv + 1;
        for (; i--; q++) {
            if (p->rect_min.x > q->x)
                p->rect_min.x = q->x;
            if (p->rect_min.y > q->y)
                p->rect_min.y = q->y;
            if (p->rect_max.x < q->x)
                p->rect_max.x = q->x;
            if (p->rect_max.y < q->y)
                p->rect_max.y = q->y;
        }
    }
    if (!parent) {
        p->clip_min = p->rect_min;
        p->clip_max = p->rect_max;
        if (p->clip_min.x < -PORTAL_CLIP_EDGE)
            p->clip_min.x = -PORTAL_CLIP_EDGE;
        if (p->clip_min.x > PORTAL_CLIP_EDGE)
            p->clip_min.x = PORTAL_CLIP_EDGE;
        if (p->clip_min.y < -PORTAL_CLIP_EDGE)
            p->clip_min.y = -PORTAL_CLIP_EDGE;
        if (p->clip_min.y > PORTAL_CLIP_EDGE)
            p->clip_min.y = PORTAL_CLIP_EDGE;
        if (p->clip_max.x < -PORTAL_CLIP_EDGE)
            p->clip_max.x = -PORTAL_CLIP_EDGE;
        if (p->clip_max.x > PORTAL_CLIP_EDGE)
            p->clip_max.x = PORTAL_CLIP_EDGE;
        if (p->clip_max.y < -PORTAL_CLIP_EDGE)
            p->clip_max.y = -PORTAL_CLIP_EDGE;
        if (p->clip_max.y > PORTAL_CLIP_EDGE)
            p->clip_max.y = PORTAL_CLIP_EDGE;
        if (p->clip_min.x != p->clip_max.x && p->clip_min.y != p->clip_max.y)
            ParsePortalsInSector(sct, p);
    } else if (parent->clip_min.x <= p->rect_max.x && parent->clip_max.x >= p->rect_min.x &&
        parent->clip_min.y <= p->rect_max.y && parent->clip_max.y >= p->rect_min.y) {
        if (parent->clip_min.x > p->rect_min.x)
            p->clip_min.x = parent->clip_min.x;
        else
            p->clip_min.x = p->rect_min.x;
        if (parent->clip_max.x < p->rect_max.x)
            p->clip_max.x = parent->clip_max.x;
        else
            p->clip_max.x = p->rect_max.x;
        if (parent->clip_min.y > p->rect_min.y)
            p->clip_min.y = parent->clip_min.y;
        else
            p->clip_min.y = p->rect_min.y;
        if (parent->clip_max.y < p->rect_max.y)
            p->clip_max.y = parent->clip_max.y;
        else
            p->clip_max.y = p->rect_max.y;
        ParsePortalsInSector(sct, p);
    }
}

#define SCT_LOOK_STACK_SIZE 100         // the walk's stack of sectors (the name is a guess)

// The stack of the sectors the walk is in (PS2 names): a sector reached again through a portal without a twin marks
// those it went through since (SCTF_OCCLUDER_OFF)
// GLOBAL: LS3DF 0x101b4410
// GLOBAL: LS3DF11 0x101b1530
static I3D_sector *SctLookStck[SCT_LOOK_STACK_SIZE];

// GLOBAL: LS3DF 0x101b45e4
// GLOBAL: LS3DF11 0x101b1704
static I3D_sector **pTopSct = NULL;

// The stack ran over (nothing reads it)
// GLOBAL: LS3DF 0x101b45e8
// GLOBAL: LS3DF11 0x101b1708
static bool SctLookStckStop = false;

// The walk into a sector through portal p (the camera's own sector without one): its frames culled to what p lets the
// camera see, then on through those of its portals (and of the other sectors' portals into it) the camera looks
// out through, unless the sector is on the walk's stack already. Through a portal the camera is near enough to.
// FUNCTION: LS3DF 0x10044da0
// FUNCTION: LS3DF11 0x10042e20
void ParsePortalsInSector(I3D_sector *sct, I3D_portal *p)
{
    if (!sct->IsOn() || (p && !(p->portal_flags & PORTALF_ON)))
        return;
    if (p) {
        S_vector d = p->center - pCurrentCamera->GetWorldPos();
        float fcp = pCurrentCamera->fcp;
        if (d.Magnitude2() > p->radius * p->radius + fcp * fcp * 1.2)
            return;
    }
    CTP_PartlyOffPortal = false;
    if (p) {
        if (p->range_2 > 0.0f) {
            S_vector d = p->center - pCurrentCamera->GetWorldPos();
            if (d.Magnitude2() / FOVDistCorrection2 > p->range_2) {
                if (p->portal_flags & PORTALF_RANGE_STOP)
                    return;
                CTP_PartlyOffPortal = true;
            }
        }
        p->portal_flags |= PORTALF_PASSED;
        if (!p->twin && p->connect_sector == sct) {
            I3D_sector **s = pTopSct;
            if (s < SctLookStck + SCT_LOOK_STACK_SIZE) {
                while (s > SctLookStck) {
                    I3D_sector *t = *--s;
                    if (t == sct)
                        break;
                    t->sct_flags |= SCTF_OCCLUDER_OFF;
                }
            }
        }
    }
    if (sct->sct_flags & SCTF_IN_WALK)
        return;
    sct->sct_flags |= SCTF_VISIBLE;
    sct->sct_flags |= SCTF_IN_WALK;
    if (pTopSct < SctLookStck + SCT_LOOK_STACK_SIZE)
        *pTopSct++ = sct;
    else
        SctLookStckStop = true;
    if (!(sct->sct_flags & SCTF_CULLED)) {
        sct->m_pNextVisual = NULL;
        CullThruPortal_First(sct, p, 0);
        OCCL_PrepareSector2(sct);
    } else {
        CTP_pSector = sct;
        CullThruPortal(sct, p, 0);
    }
    S_vector cpos = pCurrentCamera->GetWorldPos();
    I3D_portal **pp = &sct->portals[0];
    int i;
    for (i = sct->portals.size(); i--; pp++) {
        I3D_portal *pt = *pp;
        if (cpos.Dot(pt->plane.normal) + pt->plane.d > 0.0f && !(pt->portal_flags & PORTALF_OCCLUDED))
            ParsePortal(p, pt, false);
    }
    pp = &sct->portals_in[0];
    for (i = sct->portals_in.size(); i--; pp++) {
        I3D_portal *pt = *pp;
        if (!pt->twin) {
            if (cpos.Dot(pt->plane.normal) + pt->plane.d < 0.0f && !(pt->portal_flags & PORTALF_OCCLUDED))
                ParsePortal(p, pt, true);
        }
    }
    pTopSct--;
    sct->sct_flags ^= SCTF_IN_WALK;
}

void ParsePortalsInSector_Begin(I3D_sector *sct)
{
    SctLookStckStop = false;
    pTopSct = SctLookStck;
    ParsePortalsInSector(sct, NULL);
}

// Connects the portals: two of different sectors at the same place (their centers apart less than a tenth of their
// common box) are twins, each leading into the other's sector. The others lead into the sector their first vertex is
// in, else the primary sector.
// - PS2's shapes: the box in six floats, each set from the first vertex, the centers' tests nested, and a count for
//   each portal (one count for both moves the scene's spilled pointer to the other slot).
// - The centers are scaled component by component (through operator*= VC6 doesn't let the last product consume the
//   reciprocal), and the second portal's count and vertices are taken before its center is zeroed.
// FUNCTION: LS3DF 0x100450a0
// FUNCTION: LS3DF11 0x10043120
void UpdatePortalInterconnection(I3D_scene *scene)
{
    I3D_portal *p = scene->portals;
    if (!p)
        return;
    do {
        if (!p->connect_sector) {
            I3D_portal *p1 = p->next_in_scene;
            while (p1 != scene->portals) {
                if (p1->connect_sector) {
                    p1 = p1->next_in_scene;
                    continue;
                }
                const S_vector *v = (const S_vector *)p->verts_w;
                S_vector c1 = *v;
                float min_x = v->x, min_y = v->y, min_z = v->z;
                float max_x = v->x, max_y = v->y, max_z = v->z;
                int n = p->num_verts;
                int i = n - 1;
                v++;
                for (; i--; v++) {
                    if (min_x > v->x)
                        min_x = v->x;
                    if (min_y > v->y)
                        min_y = v->y;
                    if (min_z > v->z)
                        min_z = v->z;
                    if (max_x < v->x)
                        max_x = v->x;
                    if (max_y < v->y)
                        max_y = v->y;
                    if (max_z < v->z)
                        max_z = v->z;
                    c1 += *v;
                }
                c1.x /= n;
                c1.y /= n;
                c1.z /= n;
                int n2 = p1->num_verts;
                v = (const S_vector *)p1->verts_w;
                S_vector c2(0.0f, 0.0f, 0.0f);
                for (i = n2; i--; v++) {
                    S_vector u = *v;
                    if (min_x > u.x)
                        min_x = u.x;
                    if (min_y > u.y)
                        min_y = u.y;
                    if (min_z > u.z)
                        min_z = u.z;
                    if (max_x < u.x)
                        max_x = u.x;
                    if (max_y < u.y)
                        max_y = u.y;
                    if (max_z < u.z)
                        max_z = u.z;
                    c2 += u;
                }
                c2.x /= n2;
                c2.y /= n2;
                c2.z /= n2;
                if (max_x - min_x < .01)
                    max_x = min_x + .1;
                if (max_y - min_y < .01)
                    max_y = min_y + .1;
                if (max_z - min_z < .01)
                    max_z = min_z + .1;
                if (fabs(c2.x - c1.x) <= (max_x - min_x) * .1) {
                    if (fabs(c2.y - c1.y) <= (max_y - min_y) * .1) {
                        if (fabs(c2.z - c1.z) <= (max_z - min_z) * .1) {
                            if (p1->sector != p->sector) {
                                p->twin = p1;
                                p1->twin = p;
                                p->connect_sector = p1->sector;
                                p1->connect_sector = p->sector;
                                p->sector->portals_in.push_back(p1);
                                p1->sector->portals_in.push_back(p);
                                p1 = scene->portals;
                            } else {
                                p->portal_flags |= PORTALF_IN_PORTAL;
                                p1->portal_flags |= PORTALF_IN_PORTAL;
                                p1 = p1->next_in_scene;
                                dbgPrintf("!! Portal in portal (sector \"%s\")", p->sector->GetName());
                            }
                            continue;
                        }
                    }
                }
                p1 = p1->next_in_scene;
            }
        }
        if (!p->connect_sector) {
            p->twin = NULL;
            S_vector pos = (const S_vector &)p->verts_w[0];
            I3D_sector *s = scene->sectors;
            for (int i = scene->num_sectors; i--; s = s->next_in_scene) {
                if (s->CheckPoint(pos) && s != p->sector) {
                    p->connect_sector = s;
                    s->portals_in.push_back(p);
                    break;
                }
            }
            if (!p->connect_sector) {
                p->connect_sector = scene->GetPrimarySector();
                scene->GetPrimarySector()->portals_in.push_back(p);
            }
        }
        p = p->next_in_scene;
    } while (p != scene->portals);
}

void ReportBadPortals(I3D_scene *scene)
{
    I3D_portal *p = scene->portals;
    if (!p)
        return;
    do {
        if (p->portal_flags & PORTALF_DIVIDES)
            dbgPrintf("!! Portal divides sector (portal in sector \"%s\" to sector \"%s\" - autorepair CAN'T be used )",
                p->sector->GetName(), p->connect_sector->GetName());
        p = p->next_in_scene;
    } while (p != scene->portals);
}

// The frame's walk through the portals: the sectors made ready and the portals connected where they changed, then from
// the camera's sector out through the portals the camera sees, and the scene's backdrop, omni and near sectors with
// their own views
// FUNCTION: LS3DF 0x10045700
// FUNCTION: LS3DF11 0x10043780
void ProcessPortals(I3D_scene *scene)
{
    if (!scene)
        return;
    if (scene->sector_version != sectorVersion) {
        scene->sector_version = sectorVersion;
        scene->MakeReadySectors();
    }
    if (scene->portal_version != portalVersion) {
        scene->portal_version = portalVersion;
        UpdatePortalInterconnection(scene);
        ReportBadPortals(scene);
    }
    OCCL_UpdateOcclLists(scene);
    I3D_sector *cam_sector = pCurrentCamera->sector;
    if (!cam_sector)
        return;
    if (scene->portals) {
        for (I3D_portal *p = scene->portals->next_in_scene; p != scene->portals; p = p->next_in_scene) {
            p->parse_flags = 0;
            p->portal_flags &= ~PORTALF_PASSED;
        }
    }
    int i = scene->num_sectors;
    I3D_sector *s = scene->sectors;
    while (i--) {
        s->sct_flags &= ~(SCTF_VISIBLE | SCTF_CULLED | SCTF_OCCLUDER_OFF);
        s = s->next_in_scene;
    }
    scene->GetPrimarySector()->m_pNextVisual = NULL;
    scene->backdrop_sector->m_pNextVisual = NULL;
    scene->omni_sector->m_pNextVisual = NULL;
    scene->near_sector->m_pNextVisual = NULL;
    scene->GetPrimarySector()->sct_flags &= ~(SCTF_VISIBLE | SCTF_CULLED | SCTF_OCCLUDER_OFF);
    ParsePortalsInSector_Begin(cam_sector);
    scene->backdrop_sector->sct_flags &= ~(SCTF_VISIBLE | SCTF_CULLED | SCTF_OCCLUDER_OFF);
    CullThruPortal_First(scene->backdrop_sector, NULL, SCTF_BACKDROP);
    scene->omni_sector->sct_flags &= ~(SCTF_VISIBLE | SCTF_CULLED | SCTF_OCCLUDER_OFF);
    CullThruPortal_First(scene->omni_sector, NULL, 0);
    scene->near_sector->sct_flags &= ~(SCTF_VISIBLE | SCTF_CULLED | SCTF_OCCLUDER_OFF);
    CullThruPortal_First(scene->near_sector, NULL, SCTF_NEAR);
}

// The vertex count (a byte), then the members from the flags to the last vertex: 0x1c bytes before the vertices, where
// PS2's reads 0x20, its own layout's
// FUNCTION: LS3DF 0x100458f0
// FUNCTION: LS3DF11 0x10043970
void I3D_portal::LoadImage()
{
    num_verts = 0;
    dtaRead(LoadImageHandle, &num_verts, 1);
    dtaRead(LoadImageHandle, &portal_flags, (char *)&verts[num_verts] - (char *)&portal_flags);
}
