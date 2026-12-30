// The scene (PS2 I3d_scene.cpp), at 0x10048a00-0x1004e9b0 in the original (1.1's 0x10046950-0x1004c810): I3D_scene in
// PS2's order, with the PC's shadow and mirror lists after Close. After the last function come the copies of the C_list
// functions of the weather's structures, and of the scene's inline functions, the linker kept. Names are the PS2
// build's unless noted. 1.1's SetAnimTime leaves last_time; its weather's vertex buffer has 1.1's own Lock and m_Free
// (VBManager.h).
// - /YX (tools/autopch.py): the header's zero vector has its $E after SetBackdropRange (0x1004a860), which it takes
//   with rw_data.h in front of the math header (the file uses nothing of it: of the headers tried, only its class's
//   in-class destructor has the weight). The buffer headers, render.h, IGraph.h and the sound's follow, then
//   <vector> and <algorithm> and I3D.h, as the lit object's: setNewFogState's copy then comes after
//   m_RenderWeatherSystem, and the in-class functions' copies (SetCallback, LinkTo; folded UpdateEnvTexture,
//   SetViewportOrigin, Duplicate) after the templates.
// - .bss: the statics and their guards come where their decorated names hash to (tools/bsshash.py), which takes
//   the constructor, m_UpdateSoundProperties and m_UpdateWeatherSystem private (as H&D's scene has its constructor
//   and UpdateSoundProperties), the number the buffer headers' <list> gives the guards, and last_time in the
//   function's 13th block (m_UpdateSoundProperties' comment).
#include "rw_data.h"
#include "I3D/render/IBManager.h"
#include "I3D/render/VBManager.h"
#include "I3D/render/render.h"
#include "IGraph/IGraph.h"
#include "ISound/ISound.h"
#include "ISound/eax.h"
#include <vector>
#include <algorithm>
#include "I3D/I3D.h"
#include <mmsystem.h>

// The point the transformations give, with 1 / w (PS2 name)
struct S_vector4 : public S_vector {
    float w;
};

// A weather particle's vertex, 12 to a particle (the name is a guess)
struct WS_VERTEX {
    S_vector pos;
    uint color;
    float u, v;
};

// ITexture.cpp
void UnloadManagedTextures();

// I3d_driver.cpp
extern int driverTickTime;

// render.cpp: the areas the camera is in, and the sectors it was last in
extern C_list<I3D_area *> CurrentActiveAreaList;
extern I3D_sector *pLastCameraSector;
extern I3D_sector *pPrevLastCameraSector;

// The sectors near the camera, and the weather regions near it (the file's globals static, as PS2 binds them)
// GLOBAL: LS3DF 0x101b4e4c
// GLOBAL: LS3DF11 0x101b1f6c
static C_list<I3D_sector *> WSNearSectorList;

// GLOBAL: LS3DF 0x101b4e60
// GLOBAL: LS3DF11 0x101b1f80
static C_list<DUMMY_STRUCT *> WSNearDummyList;

// The sound environment outside every sector: m_UpdateSoundProperties blends from it without a previous sector
// GLOBAL: LS3DF 0x101b4e78
// GLOBAL: LS3DF11 0x101b1f98
static S_sector_sound_properties InitialSoundProp;

// SetSpace's parameter, for sceneSS
// GLOBAL: LS3DF 0x101b4e5c
// GLOBAL: LS3DF11 0x101b1f7c
static bool SetSpaceParam;

// Four bytes nothing references, in both versions, right after the file's hashed globals, zero-initialized: 3.76's
// G_pFFRoot (target/LS3D.dll, the fast find tree's root there), which 1.2 left without a use
// GLOBAL: LS3DF 0x101b4ef8
// GLOBAL: LS3DF11 0x101b2018
I3D_frame *G_pFFRoot = NULL;

// The weather system's state the scenes share. VC6 lays out zero-initialized globals in declaration order after the
// ones its hash places, and these come in PS2's .sbss order: the particles' vertex buffer, the scene whose colors it
// holds, the number of particles it has room for, the scenes, the particles in it and their texture.
// GLOBAL: LS3DF 0x101b4efc
// GLOBAL: LS3DF11 0x101b201c
static COMPLETE_VB_STRUCT WSComplVBStr = {NULL, NULL, 0};

// GLOBAL: LS3DF 0x101b4f08
// GLOBAL: LS3DF11 0x101b2028
static I3D_scene *WSLastScene = NULL;

// GLOBAL: LS3DF 0x101b4f0c
// GLOBAL: LS3DF11 0x101b202c
static int MaxWECnt = 0;

// GLOBAL: LS3DF 0x101b4f10
// GLOBAL: LS3DF11 0x101b2030
static int WSRefCnt = 0;

// GLOBAL: LS3DF 0x101b4f14
// GLOBAL: LS3DF11 0x101b2034
static uint CurrentWECnt = 0;

// GLOBAL: LS3DF 0x101b4f18
// GLOBAL: LS3DF11 0x101b2038
static ITexture *pSnowTexture = NULL;

// The scene's sectors' names: PS2's arrays, which the original's .data has in this order (as literals they would come
// reversed)
// GLOBAL: LS3DF 0x100a85b8
// GLOBAL: LS3DF11 0x100a5720
static char primarySectorName[] = "Primary sector";

// GLOBAL: LS3DF 0x100a85c8
// GLOBAL: LS3DF11 0x100a5730
static char backSectorName[] = "Backdrop sector";

// GLOBAL: LS3DF 0x100a85d8
// GLOBAL: LS3DF11 0x100a5740
static char omniSectorName[] = "Omni sector";

// GLOBAL: LS3DF 0x100a85e4
// GLOBAL: LS3DF11 0x100a574c
static char nearSectorName[] = "Near sector";

// FUNCTION: LS3DF 0x10048ab0
// FUNCTION: LS3DF11 0x10046a00
I3D_scene::I3D_scene()
{
    m_Type = FRAME_SCENE;
    ipol_set = NULL;
    cb_flags = 0;
    callback = NULL;
    bg_color = S_vector(0.0f, .5f, .4f);
    backdrop_ncp = 1.0f;
    backdrop_fcp = 10000.0f;
    current_camera = NULL;
    num_portals = 0;
    portals = NULL;
    portal_version = 0;
    num_sectors = 0;
    sectors = NULL;
    sector_version = 0;
    num_occluders = 0;
    occluders = NULL;
    occluder_added = false;
    occluders_changed = false;
    num_areas = 0;
    areas = NULL;
    areas_changed = false;
    listener = NULL;
    m_FrmFlags |= FRMFLAGS_LOCKED;

    static I3D_bbox bigBox(S_vector(-10000.0f, -10000.0f, -10000.0f), S_vector(10000.0f, 10000.0f, 10000.0f));

    primary_sector = (I3D_sector *)pI3DDriver->CreateFrame(FRAME_SECTOR);
    primary_sector->I3D_frame::SetName(primarySectorName);
    primary_sector->scene = this;
    primary_sector->sct_flags |= SCTF_PRIMARY;
    primary_sector->m_FrmFlags |= FRMFLAGS_LOCKED;
    primary_sector->SetHRBBox(bigBox);
    backdrop_sector = (I3D_sector *)pI3DDriver->CreateFrame(FRAME_SECTOR);
    backdrop_sector->I3D_frame::SetName(backSectorName);
    backdrop_sector->scene = this;
    backdrop_sector->sct_flags |= SCTF_BACKDROP;
    backdrop_sector->m_FrmFlags |= FRMFLAGS_LOCKED;
    backdrop_sector->SetHRBBox(bigBox);
    omni_sector = (I3D_sector *)pI3DDriver->CreateFrame(FRAME_SECTOR);
    omni_sector->I3D_frame::SetName(omniSectorName);
    omni_sector->scene = this;
    omni_sector->sct_flags |= SCTF_OMNI;
    omni_sector->m_FrmFlags |= FRMFLAGS_LOCKED;
    near_sector = (I3D_sector *)pI3DDriver->CreateFrame(FRAME_SECTOR);
    near_sector->I3D_frame::SetName(nearSectorName);
    near_sector->scene = this;
    near_sector->sct_flags |= SCTF_NEAR;
    near_sector->m_FrmFlags |= FRMFLAGS_LOCKED;
    SetRect(&viewport, 0, 0, pGlobalIGraph->Scrn_sx(), pGlobalIGraph->Scrn_sy());

    WSRefCnt++;
    ws_flags = 0;
    WeatherSystemReset();
    if (!pSnowTexture)
        pGlobalIGraph->CreateITexture("Snow.tga", NULL, ITC_ALPHA, &pSnowTexture);
    InitialSoundProp.SetupDefaults();
}

// FUNCTION: LS3DF 0x10048ed0
// FUNCTION: LS3DF11 0x10046e20
I3D_scene::~I3D_scene()
{
    Close();
    if (current_camera) {
        current_camera->scene = NULL;
        current_camera->sector = NULL;
        current_camera->Release();
        current_camera = NULL;
    }
    if (primary_sector)
        primary_sector->Release();
    if (backdrop_sector)
        backdrop_sector->Release();
    if (omni_sector)
        omni_sector->Release();
    if (near_sector)
        near_sector->Release();
    delete listener;
    if (--WSRefCnt <= 0) {
        if (pSnowTexture) {
            pSnowTexture->Release();
            pSnowTexture = NULL;
        }
        if (WSComplVBStr.vb) {
            cVBMan.m_Free(WSComplVBStr);
            memset(&WSComplVBStr, 0, sizeof(WSComplVBStr));
        }
    }
    pI3DDriver->scenes.fast_pop(this);
}

// Deletes the animation set and releases the frames the scene owns. Close inlines it; the linker drops its copy.
void I3D_scene::m_freeOwnedFrames()
{
    delete ipol_set;
    ipol_set = NULL;
    I3D_frame **p = &owned_frames[0];
    for (int k = owned_frames.size(); k--; p++) {
        (*p)->m_pOwner = NULL;
        (*p)->Release();
    }
    owned_frames.reset();
    if (current_camera)
        current_camera->sector = NULL;
}

// FUNCTION: LS3DF 0x10049120
// FUNCTION: LS3DF11 0x10047080
SCN_CALLBACK *I3D_scene::SetCallback(SCN_CALLBACK *const cb, uint flags)
{
    if (!cb)
        cb_flags = 0;
    else
        cb_flags = flags;
    SCN_CALLBACK *old = callback;
    callback = cb;
    return old;
}

// FUNCTION: LS3DF 0x10049160
// FUNCTION: LS3DF11 0x100470c0
LS3D_RESULT I3D_scene::Render()
{
    return pI3DDriver->Render(this);
}

// The primary sector's frames, then the other sectors' the flags ask for
// FUNCTION: LS3DF 0x10049180
// FUNCTION: LS3DF11 0x100470e0
LS3D_RESULT I3D_scene::EnumFrames(I3D_ENUMPROC *proc, uint user, uint flags, const char *mask) const
{
    LS3D_RESULT ret = primary_sector->EnumFrames(proc, user, flags, mask);
    if (ret < 0)
        return ret;
    if (flags & ENUMF_BACKDROP) {
        ret = backdrop_sector->EnumFrames(proc, user, flags, mask);
        if (ret < 0)
            return ret;
    }
    if (flags & ENUMF_OMNI) {
        ret = omni_sector->EnumFrames(proc, user, flags, mask);
        if (ret < 0)
            return ret;
    }
    if (flags & ENUMF_NEAR)
        return near_sector->EnumFrames(proc, user, flags, mask);
    return ret;
}

// FUNCTION: LS3DF 0x10049210
// FUNCTION: LS3DF11 0x10047170
I3D_frame *I3D_scene::FindFrame(const char *name, uint flags) const
{
    I3D_frame *frm = primary_sector->GetChildFrame(name, flags);
    if (frm)
        return frm;
    if (flags & ENUMF_BACKDROP) {
        frm = backdrop_sector->GetChildFrame(name, flags);
        if (frm)
            return frm;
    }
    if (flags & ENUMF_OMNI) {
        frm = omni_sector->GetChildFrame(name, flags);
        if (frm)
            return frm;
    }
    if (flags & ENUMF_NEAR) {
        frm = near_sector->GetChildFrame(name, flags);
        if (frm)
            return frm;
    }
    return NULL;
}

// The scene takes a reference; an emitter is ticked
// FUNCTION: LS3DF 0x10049290
// FUNCTION: LS3DF11 0x100471f0
void I3D_scene::AddFrame(I3D_frame *const frame)
{
    if (frame->m_pOwner == frame)
        return;
    frame->m_RefCount++;
    frame->DeleteFromOwner();
    frame->m_pOwner = this;
    owned_frames.push_back(frame);
    if (frame->GetType() != FRAME_EMITOR)
        return;
    I3D_frame **p = &tick_frames[0];
    for (int i = tick_frames.size(); i--; p++) {
        if (*p == frame)
            return;
    }
    tick_frames.push_back(frame);
    frame->m_FrmFlags |= FRMFLAGS_TICK;
}

// FUNCTION: LS3DF 0x10049400
// FUNCTION: LS3DF11 0x10047360
LS3D_RESULT I3D_scene::DeleteFrame(I3D_frame *const frame)
{
    if (owned_frames.fast_pop(frame)) {
        frame->m_pOwner = NULL;
        if (frame->m_FrmFlags & FRMFLAGS_TICK) {
            frame->m_FrmFlags &= ~FRMFLAGS_TICK;
            tick_frames.fast_pop(frame);
        }
        if (frame->m_RefCount > 0)
            frame->Release();
        return I3D_OK;
    }
    return I3DERR_OBJECTNOTFOUND;
}

// FUNCTION: LS3DF 0x10049520
// FUNCTION: LS3DF11 0x10047480
void I3D_scene::SetGlobalColor(const S_vector &color)
{
    int i = primary_sector->lights.size();
    I3D_light **lights = &primary_sector->lights[0];
    while (i--)
        lights[i]->SetDiffuse(color);
}

// The lights' brightness at pos: the colors' luminance, faded over a point light's range and a spot's cone, the ambient
// lights' added in; with I3D_LIGHTNESS_TESTCOL only the lights a ray from pos reaches
// FUNCTION: LS3DF 0x10049560
// FUNCTION: LS3DF11 0x100474c0
float I3D_scene::GetLightness(const S_vector &pos, I3D_sector *sector, uint flags, I3D_frame *const frame)
{
    if (!sector) {
        sector = GetSector(pos, NULL);
        if (!sector)
            return 0.0f;
    }
    float ambient = 0.0f;
    float lightness = 0.0f;
    I3D_light **lights = &sector->lights[0];
    for (int i = sector->lights.size(); i--; ) {
        I3D_light *lt = lights[i];
        if (!lt->IsOn())
            continue;
        if (!(lt->mode & I3DLIGHTMODE_LIGHTNESS))
            continue;
        float f = lt->color.x * .3f + lt->color.y * .6f + lt->color.z * .1f;
        switch (lt->ltype) {
        case I3DLIGHT_AMBIENT:
            ambient += f;
            continue;
        case I3DLIGHT_SPOT: {
            S_vector dir = pos - lt->w_pos;
            dir.Normalize();
            float a = dir.Dot(lt->w_dir);
            if (a <= lt->outer_cos)
                continue;
            if (a <= lt->inner_cos)
                f *= (a - lt->outer_cos) * lt->cone_scale;
        }
            // fall through
        case I3DLIGHT_POINT: {
            float dist = (pos - lt->w_pos).Magnitude();
            if (dist >= lt->far_range)
                continue;
            if (dist > lt->near_range)
                f *= (lt->far_range - dist) / (lt->far_range - lt->near_range);
        } break;
        case I3DLIGHT_DIRECTIONAL:
            break;
        case I3DLIGHT_NULL:
        case I3DLIGHT_FOG:
        case I3DLIGHT_POINTAMBIENT:
        case I3DLIGHT_POINTFOG:
            continue;
        }
        if (flags & I3D_LIGHTNESS_TESTCOL) {
            uint col_flags = COLF_OMNI_SECTOR | COLF_FIRST_HIT;
            S_vector dir;
            if (lt->ltype == I3DLIGHT_DIRECTIONAL) {
                dir = -lt->w_dir;
                col_flags = COLF_OMNI_SECTOR | COLF_INFINITE | COLF_FIRST_HIT;
            } else
                dir = lt->w_pos - pos;
            if (TestColGeo(pos, dir, col_flags, NULL, NULL, NULL, NULL, NULL, frame, 0))
                continue;
        }
        lightness += f;
    }
    float ret = lightness + ambient;
    if (ret < 0.0f)
        return 0.0f;
    return ret < 1.0 ? ret : 1.0;
}

// FUNCTION: LS3DF 0x100499a0
// FUNCTION: LS3DF11 0x10047900
void I3D_scene::SetActiveCamera(I3D_camera *cam)
{
    if (current_camera == cam)
        return;
    if (current_camera) {
        current_camera->scene = NULL;
        current_camera->sector = NULL;
        current_camera->Release();
    }
    current_camera = cam;
    if (cam) {
        cam->m_RefCount++;
        current_camera->scene = this;
        current_camera->sector = GetSector(current_camera->GetWorldPos(), NULL);
    }
}

// The world position and direction of a ray through the screen point, from the active camera
// FUNCTION: LS3DF 0x10049a30
// FUNCTION: LS3DF11 0x10047990
LS3D_RESULT I3D_scene::UnmapScreenPoint(int x, int y, S_vector &pos, S_vector &dir) const
{
    if (!current_camera)
        return I3DERR_NOTINITIALIZED;
    float half_x = pGlobalIGraph->Scrn_sx() * .5f;
    float half_y = pGlobalIGraph->Scrn_sy() * .5f;
    I3D_camera *cam = current_camera;
    float fx = (x - half_x) / half_x;
    float fy = (y - half_y) / half_y;
    if (cam->orthogonal) {
        float s = 1.0f / cam->ortho_scale;
        pos = S_vector(s * fx, -(fy / current_camera->aspect_ratio * s), 0.0f) * cam->GetMatrix();
        S_vector v = current_camera->GetMatrix()(2);
        v.Normalize();
        dir = v;
    } else {
        pos = cam->GetWorldPos();
        S_vector v(fx * current_camera->ncp_x, -(fy * current_camera->ncp_y), current_camera->ncp);
        S_matrix m = current_camera->view_inv;
        dir = v.RotateByMatrix(m);
        dir.Normalize();
    }
    return I3D_OK;
}

// The points on the screen, with 1 / w
// FUNCTION: LS3DF 0x10049e60
// FUNCTION: LS3DF11 0x10047dc0
LS3D_RESULT I3D_scene::TransformPoints(const S_vector *in, S_vector4 *out, uint num) const
{
    if (!current_camera)
        return I3DERR_NOTINITIALIZED;
    const S_matrix &vp = current_camera->m_view_proj;
    float half_x = pGlobalIGraph->Scrn_sx() * .5;
    float half_y = pGlobalIGraph->Scrn_sy() * .5;
    while (num--) {
        const S_matrix &m = *pViewProjMatrix;
        float w = m(0, 3) * in->x + m(1, 3) * in->y + m(2, 3) * in->z + m(3, 3);
        if (IsAbsMrgZero(w))
            out->w = 1e16f;
        else
            out->w = 1.0 / w;
        (S_vector &)*out = *in * vp;
        out->x = (out->x * out->w + 1.0f) * half_x;
        out->y = (1.0f - out->y * out->w) * half_y;
        in++;
        out++;
    }
    return I3D_OK;
}

// C_list::push_back_unique: its search reads the count into a register of its own, which the inlined push_back's
// test reuses; the search written out here (loop forms, a count local, a flag, find()) reloads it
// FUNCTION: LS3DF 0x10049f90
// FUNCTION: LS3DF11 0x10047ef0
void I3D_scene::AddTickFrame(I3D_frame *const frame)
{
    tick_frames.push_back_unique(frame);
    frame->m_FrmFlags |= FRMFLAGS_TICK;
}

// FUNCTION: LS3DF 0x1004a050
// FUNCTION: LS3DF11 0x10047fb0
LS3D_RESULT I3D_scene::DeleteTickFrame(I3D_frame *const frame)
{
    if (tick_frames.fast_pop(frame)) {
        frame->m_FrmFlags &= ~FRMFLAGS_TICK;
        return I3D_OK;
    }
    return I3DERR_OBJECTNOTFOUND;
}

// A frame may take itself out of the list when it is ticked
// FUNCTION: LS3DF 0x1004a0e0
// FUNCTION: LS3DF11 0x10048040
void I3D_scene::Tick(int time)
{
    for (int i = 0; i < tick_frames.size(); i++) {
        I3D_frame *frm = tick_frames[i];
        frm->Tick(time);
        if (frm != tick_frames[i])
            i--;
    }
    if (ipol_set)
        ipol_set->Tick(time);
}

// FUNCTION: LS3DF 0x1004a140
// FUNCTION: LS3DF11 0x100480a0
I3D_sector *I3D_scene::CreateSector()
{
    I3D_sector *sct = new I3D_sector;
    if (!sct)
        return NULL;
    sct->AddToRemoveFromSceneRing(this);
    return sct;
}

// FUNCTION: LS3DF 0x1004a1d0
// FUNCTION: LS3DF11 0x10048130
I3D_sector *I3D_scene::GetSector(const S_vector &pos, I3D_sector *hint) const
{
    if (hint && !(hint->sct_flags & SCTF_PRIMARY) && hint->CheckPoint(pos))
        return hint;
    I3D_sector *sct = sectors;
    for (int i = num_sectors; i--; sct = sct->next_in_scene) {
        if (sct->CheckPoint(pos))
            return sct;
    }
    return primary_sector;
}

// FUNCTION: LS3DF 0x1004a240
// FUNCTION: LS3DF11 0x100481a0
I3D_sector *I3D_scene::GetSector(const S_vector &pos, I3D_sector **list, int num) const
{
    while (num--) {
        if (list[num]->CheckPoint(pos))
            return list[num];
    }
    return primary_sector;
}

// Links the frame to the sector at pos, unless it is in the backdrop or omni sector
// FUNCTION: LS3DF 0x1004a280
// FUNCTION: LS3DF11 0x100481e0
LS3D_RESULT I3D_scene::SetFrameSectorPos(I3D_frame *frame, const S_vector &pos) const
{
    I3D_frame *frm;
    for (frm = frame->m_pParent; frm; frm = frm->m_pParent) {
        if (frm->GetType() == FRAME_SECTOR) {
            if (((I3D_sector *)frm)->sct_flags & SCTF_BACKDROP)
                return I3D_OK;
            if (((I3D_sector *)frm)->sct_flags & SCTF_OMNI)
                return I3D_OK;
            break;
        }
    }
    I3D_sector *sct = GetSector(pos, NULL);
    if (frm == sct)
        return I3D_OK;
    return frame->LinkTo(sct, I3DLINK_UPDMATRIX);
}

// FUNCTION: LS3DF 0x1004a300
// FUNCTION: LS3DF11 0x10048260
LS3D_RESULT I3D_scene::Open(const char *file_name, uint flags, I3D_LOAD_CB_PROC *cb, void *context)
{
    Close();
    if (!file_name)
        return I3D_OK;
    LS3D_RESULT ret = LoadHierarchy(file_name, flags, cb, context, primary_sector);
    if (current_camera)
        current_camera->Update();
    MakeReadySectors();
    return ret;
}

// FUNCTION: LS3DF 0x1004a390
// FUNCTION: LS3DF11 0x100482f0
void I3D_scene::Close()
{
    UnloadManagedTextures();
    primary_sector->m_pNextVisual = NULL;
    backdrop_sector->m_pNextVisual = NULL;
    omni_sector->m_pNextVisual = NULL;
    near_sector->m_pNextVisual = NULL;
    CurrentActiveAreaList.clear();
    for (int i = primary_sector->sounds.size(); i--; )
        primary_sector->DeleteSound(primary_sector->sounds[0]);
    for (int j = lensflares.size(); j--; )
        lensflares[j]->Release();
    lensflares.clear();
    pI3DDriver->sectors.clear();
    tick_frames.clear();
    m_freeOwnedFrames();
    pCurrentCamera = NULL;
    primary_sector->fog_light = NULL;
    backdrop_sector->fog_light = NULL;
    pLastCameraSector = NULL;
    pPrevLastCameraSector = NULL;
    primary_sector->sct_flags |= SCTF_SOUND_CHANGED;
    primary_sector->sound_blend = 0;
    primary_sector->sound_blend_time = 0;
    primary_sector->sound_props.SetupDefaults();
    m_pD3DDevice8->ResourceManagerDiscardBytes(0);
    cVBMan.m_FreeAllUnusedVBuffers(NULL);
    cIBMan.m_FreeAllUnusedIBuffers();
    I3D_shadow **s = &shadows[0];
    for (int l = shadows.size(); l--; s++)
        (*s)->scene = NULL;
    shadows.reset();
}

// FUNCTION: LS3DF 0x1004a5a0
// FUNCTION: LS3DF11 0x10048500
void I3D_scene::AddShadow(I3D_shadow *const shadow)
{
    if (shadow->scene == this)
        return;
    shadows.push_back(shadow);
    shadow->scene = this;
}

// FUNCTION: LS3DF 0x1004a640
// FUNCTION: LS3DF11 0x100485a0
LS3D_RESULT I3D_scene::DeleteShadow(I3D_shadow *const shadow)
{
    if (shadows.fast_pop(shadow)) {
        shadow->scene = NULL;
        return I3D_OK;
    }
    dbgPrintf("!! frame not found in the list  pS:0x%x   I3D_scene::DeleteShadow(", shadow);
    return I3DERR_OBJECTNOTFOUND;
}

// FUNCTION: LS3DF 0x1004a6f0
// FUNCTION: LS3DF11 0x10048650
void I3D_scene::AddMirror(I3D_mirror *const mirror)
{
    if (mirror->scene == this)
        return;
    mirrors.push_back(mirror);
    mirror->scene = this;
}

// FUNCTION: LS3DF 0x1004a790
// FUNCTION: LS3DF11 0x100486f0
LS3D_RESULT I3D_scene::DeleteMirror(I3D_mirror *const mirror)
{
    if (mirrors.fast_pop(mirror)) {
        mirror->scene = NULL;
        return I3D_OK;
    }
    dbgPrintf("!! frame not found in the list  pM:0x%x   I3D_scene::DeleteMirror(", mirror);
    return I3DERR_OBJECTNOTFOUND;
}

// FUNCTION: LS3DF 0x1004a840
// FUNCTION: LS3DF11 0x100487a0
void I3D_scene::SetBackdropRange(float near1, float far1)
{
    backdrop_ncp = near1;
    backdrop_fcp = far1;
}

// FUNCTION: LS3DF 0x1004a880
// FUNCTION: LS3DF11 0x100487e0
void I3D_scene::MakeReadySectors()
{
    struct EnumHelp {
        // FUNCTION: LS3DF 0x1004a8c0
        // FUNCTION: LS3DF11 0x10048820
        static I3DENUMRET __stdcall I3D_EnumProc(I3D_frame *frm, uint context)
        {
            ((I3D_sector *)frm)->MakeReady();
            return I3DENUMRET_OK;
        }
    };
    EnumFrames(EnumHelp::I3D_EnumProc, 0, ENUMF_SECTOR, NULL);
    int i = num_portals;
    I3D_portal *portal = portals;
    while (i--) {
        portal->UpdatePortal();
        portal = portal->next_in_scene;
    }
}

static void sceneSS(I3D_frame *frm);

// FUNCTION: LS3DF 0x1004a8d0
// FUNCTION: LS3DF11 0x10048830
void I3D_scene::SetSpace(bool world)
{
    SetSpaceParam = world;
    sceneSS(primary_sector);
}

// The objects and lightmapped objects of the hierarchy, not into models and volumes
// FUNCTION: LS3DF 0x1004a950
// FUNCTION: LS3DF11 0x100488b0
static void sceneSS(I3D_frame *frm)
{
    if (frm->m_FrmFlags & (FRMFLAGS_TARGET | FRMFLAGS_INTERPOLATOR))
        return;
    I3D_FRAME_TYPE type = frm->GetType();
    if (type == FRAME_VOLUME || type == FRAME_MODEL)
        return;
    if ((type == FRAME_VISUAL && ((I3D_visual *)frm)->GetVisualType() == I3D_VISUAL_OBJECT) ||
        ((I3D_visual *)frm)->GetVisualType() == I3D_VISUAL_LIT_OBJECT)
        ((I3D_visual *)frm)->SetSpace(SetSpaceParam);
    for (I3D_frame *f = frm->m_pChild; f; f = f->m_pNext)
        sceneSS(f);
}

// FUNCTION: LS3DF 0x1004a9c0
// FUNCTION: LS3DF11 0x10048920
LS3D_RESULT I3D_scene::SetViewport(uint x, uint y, uint sx, uint sy)
{
    viewport.left = x;
    viewport.top = y;
    viewport.right = sx;
    viewport.bottom = sy;
    viewport_size_half[0] = (sx - x) * .5f;
    viewport_size_half[1] = -(viewport.bottom - viewport.top) * .5f;
    viewport_center[0] = viewport.left + viewport_size_half[0];
    viewport_center[1] = viewport.top - viewport_size_half[1];
    return I3D_OK;
}

// FUNCTION: LS3DF 0x1004aa50
// FUNCTION: LS3DF11 0x100489b0
void I3D_scene::SetViewProjMatrix(const S_matrix &m)
{
    m_view_proj_screen = m;
    for (int i = 0; i < 4; i++) {
        m_view_proj_screen.m[i][0] = m.m[i][0] * viewport_size_half[0];
        m_view_proj_screen.m[i][1] = m.m[i][1] * viewport_size_half[1];
    }
}

// Sets the world's matrix in screen space, the world matrix times the view, projection and viewport's matrix (a copy
// of that one without a world matrix). Nothing calls it; the linker drops its copy.
void I3D_scene::SetWorldMatrix(const S_matrix *world)
{
    if (!world)
        m_world_view_proj_screen = m_view_proj_screen;
    else
        m_world_view_proj_screen.Make4X4(*world, m_view_proj_screen);
}

// Transforms the points by SetWorldMatrix's matrix into the viewport, each with its 1 / w, without clipping (3.76's
// name). Nothing calls it; the linker drops its copy.
void I3D_scene::TransformVertsNonClipped(const S_vector *src, uint src_stride, uint num, S_vector4 *dst,
    uint dst_stride) const
{
    __asm {
        push ecx
        mov edi, this
        lea eax, [edi]this.viewport_center
        lea ebx, [edi]this.m_world_view_proj_screen
        fld dword ptr [eax]
        fld dword ptr [eax + 4]
        mov ecx, num
        mov esi, src
        mov edi, dst
        push eax
        mov eax, dst_stride
        align 16
    l:
        fld dword ptr [esi]
        fmul dword ptr [ebx + 0x0c]
        fadd dword ptr [ebx + 0x3c]
        fld dword ptr [esi + 4]
        fmul dword ptr [ebx + 0x1c]
        faddp st(1), st
        fld dword ptr [esi + 8]
        fmul dword ptr [ebx + 0x2c]
        faddp st(1), st
        fst dword ptr [edi + 0x0c]
        fld1
        fdivrp st(1), st
        fst dword ptr [edi + 0x0c]
        fld dword ptr [esi]
        fmul dword ptr [ebx]
        fld dword ptr [esi + 4]
        fmul dword ptr [ebx + 0x10]
        faddp st(1), st
        fld dword ptr [esi + 8]
        fmul dword ptr [ebx + 0x20]
        faddp st(1), st
        fadd dword ptr [ebx + 0x30]
        fmul st, st(1)
        fadd st, st(3)
        fstp dword ptr [edi]
        fld dword ptr [esi]
        fmul dword ptr [ebx + 4]
        fld dword ptr [esi + 4]
        fmul dword ptr [ebx + 0x14]
        faddp st(1), st
        fld dword ptr [esi + 8]
        fmul dword ptr [ebx + 0x24]
        faddp st(1), st
        fadd dword ptr [ebx + 0x34]
        fmul st, st(1)
        fadd st, st(2)
        fstp dword ptr [edi + 4]
        fld dword ptr [esi]
        fmul dword ptr [ebx + 8]
        fld dword ptr [esi + 4]
        fmul dword ptr [ebx + 0x18]
        faddp st(1), st
        fld dword ptr [esi + 8]
        fmul dword ptr [ebx + 0x28]
        faddp st(1), st
        add esi, src_stride
        fadd dword ptr [ebx + 0x38]
        fmulp st(1), st
        fstp dword ptr [edi + 8]
        add edi, eax
        dec ecx
        jne l
        fstp dword ptr [esp]
        fstp dword ptr [esp]
        pop eax
        pop ecx
    }
}

// Gives the listener the sound environment of the sector, blended from the previous sector's, as EAX 3.0 listener
// properties: at most every 100 ms while blending
// FUNCTION: LS3DF 0x1004aaa0
// FUNCTION: LS3DF11 0x10048a00
void I3D_scene::m_UpdateSoundProperties(I3D_sector *sector, I3D_sector *prev_sector, float blend)
{
    if (!listener)
        return;
    const S_sector_sound_properties &sp = sector->sound_props;
    bool done = false;
    S_sector_sound_properties props;
    // One statement, as H&D's sources write a flag next to an assignment (`if (x) pose = y, may_turn = true;`):
    // braces here would number the block of last_time below one higher, and its name would hash elsewhere
    if (IsAbsMrgZero(1.0 - blend))
        done = true, props = sp;
    else if (!prev_sector)
        props.MakeBlend(InitialSoundProp, sp, blend, true);
    else
        props.MakeBlend(prev_sector->sound_props, sp, blend, true);
    if (pISndDriver->GetCreateFlags() & ISNDINIT_EAX30) {
        static uint last_time = timeGetTime();
        uint time = timeGetTime();
        if (done || time - last_time > 100) {
            EAXLISTENERPROPERTIES p;
            p.ulEnvironment = EAX_ENVIRONMENT_UNDEFINED;
            p.ulFlags = EAXLISTENERFLAGS_DEFAULT;
            p.flEnvironmentSize = EAXLISTENER_DEFAULTENVIRONMENTSIZE;
            p.lRoomLF = (long)(props.room_lf * 10000.0f - 10000.0f);
            if (p.lRoomLF < EAXLISTENER_MINROOMLF)
                p.lRoomLF = EAXLISTENER_MINROOMLF;
            else if (p.lRoomLF > EAXLISTENER_MAXROOMLF)
                p.lRoomLF = EAXLISTENER_MAXROOMLF;
            p.lRoomHF = (long)(props.room_hf * 10000.0f - 10000.0f);
            if (p.lRoomHF < EAXLISTENER_MINROOMHF)
                p.lRoomHF = EAXLISTENER_MINROOMHF;
            else if (p.lRoomHF > EAXLISTENER_MAXROOMHF)
                p.lRoomHF = EAXLISTENER_MAXROOMHF;
            p.flDecayTime = props.decay_time * .001f;
            if (p.flDecayTime < EAXLISTENER_MINDECAYTIME)
                p.flDecayTime = EAXLISTENER_MINDECAYTIME;
            else if (p.flDecayTime > EAXLISTENER_MAXDECAYTIME)
                p.flDecayTime = EAXLISTENER_MAXDECAYTIME;
            p.flDecayHFRatio = props.decay_hf_ratio * 1.9f + .1f;
            if (p.flDecayHFRatio < EAXLISTENER_MINDECAYHFRATIO)
                p.flDecayHFRatio = EAXLISTENER_MINDECAYHFRATIO;
            else if (p.flDecayHFRatio > EAXLISTENER_MAXDECAYHFRATIO)
                p.flDecayHFRatio = EAXLISTENER_MAXDECAYHFRATIO;
            p.lReflections = (long)(props.reflections * 11000.0f - 10000.0f);
            if (p.lReflections < EAXLISTENER_MINREFLECTIONS)
                p.lReflections = EAXLISTENER_MINREFLECTIONS;
            else if (p.lReflections > EAXLISTENER_MAXREFLECTIONS)
                p.lReflections = EAXLISTENER_MAXREFLECTIONS;
            p.flReflectionsDelay = props.reflections_delay * .001f;
            if (p.flReflectionsDelay < EAXLISTENER_MINREFLECTIONSDELAY)
                p.flReflectionsDelay = EAXLISTENER_MINREFLECTIONSDELAY;
            else if (p.flReflectionsDelay > EAXLISTENER_MAXREFLECTIONSDELAY)
                p.flReflectionsDelay = EAXLISTENER_MAXREFLECTIONSDELAY;
            p.lReverb = (long)(props.reverb * 12000.0f - 10000.0f);
            if (p.lReverb < EAXLISTENER_MINREVERB)
                p.lReverb = EAXLISTENER_MINREVERB;
            else if (p.lReverb > EAXLISTENER_MAXREVERB)
                p.lReverb = EAXLISTENER_MAXREVERB;
            p.flReverbDelay = props.reverb_delay * .001f;
            if (p.flReverbDelay < EAXLISTENER_MINREVERBDELAY)
                p.flReverbDelay = EAXLISTENER_MINREVERBDELAY;
            else if (p.flReverbDelay > EAXLISTENER_MAXREVERBDELAY)
                p.flReverbDelay = EAXLISTENER_MAXREVERBDELAY;
            p.flEnvironmentDiffusion = props.environment_diffusion;
            if (p.flEnvironmentDiffusion < EAXLISTENER_MINENVIRONMENTDIFFUSION)
                p.flEnvironmentDiffusion = EAXLISTENER_MINENVIRONMENTDIFFUSION;
            else if (p.flEnvironmentDiffusion > EAXLISTENER_MAXENVIRONMENTDIFFUSION)
                p.flEnvironmentDiffusion = EAXLISTENER_MAXENVIRONMENTDIFFUSION;
            p.flDecayLFRatio = props.decay_lf_ratio * 1.9f + .1f;
            if (p.flDecayLFRatio < EAXLISTENER_MINDECAYLFRATIO)
                p.flDecayLFRatio = EAXLISTENER_MINDECAYLFRATIO;
            else if (p.flDecayLFRatio > EAXLISTENER_MAXDECAYLFRATIO)
                p.flDecayLFRatio = EAXLISTENER_MAXDECAYLFRATIO;
            p.lRoom = (long)(props.room * 10000.0f - 10000.0f);
            if (p.lRoom < EAXLISTENER_MINROOM)
                p.lRoom = EAXLISTENER_MINROOM;
            else if (p.lRoom > EAXLISTENER_MAXROOM)
                p.lRoom = EAXLISTENER_MAXROOM;
            p.flEchoTime = props.echo_time * .001f;
            if (p.flEchoTime < EAXLISTENER_MINECHOTIME)
                p.flEchoTime = EAXLISTENER_MINECHOTIME;
            else if (p.flEchoTime > EAXLISTENER_MAXECHOTIME)
                p.flEchoTime = EAXLISTENER_MAXECHOTIME;
            p.flEchoDepth = props.echo_depth;
            if (p.flEchoDepth < EAXLISTENER_MINECHODEPTH)
                p.flEchoDepth = EAXLISTENER_MINECHODEPTH;
            else if (p.flEchoDepth > EAXLISTENER_MAXECHODEPTH)
                p.flEchoDepth = EAXLISTENER_MAXECHODEPTH;
            p.flModulationTime = props.modulation_time * .001f;
            if (p.flModulationTime < EAXLISTENER_MINMODULATIONTIME)
                p.flModulationTime = EAXLISTENER_MINMODULATIONTIME;
            else if (p.flModulationTime > EAXLISTENER_MAXMODULATIONTIME)
                p.flModulationTime = EAXLISTENER_MAXMODULATIONTIME;
            p.flModulationDepth = props.modulation_depth;
            if (p.flModulationDepth < EAXLISTENER_MINMODULATIONDEPTH)
                p.flModulationDepth = EAXLISTENER_MINMODULATIONDEPTH;
            else if (p.flModulationDepth > EAXLISTENER_MAXMODULATIONDEPTH)
                p.flModulationDepth = EAXLISTENER_MAXMODULATIONDEPTH;
            p.flRoomRolloffFactor = props.room_rolloff_factor * 10.0f;
            if (p.flRoomRolloffFactor < EAXLISTENER_MINROOMROLLOFFFACTOR)
                p.flRoomRolloffFactor = EAXLISTENER_MINROOMROLLOFFFACTOR;
            else if (p.flRoomRolloffFactor > EAXLISTENER_MAXROOMROLLOFFFACTOR)
                p.flRoomRolloffFactor = EAXLISTENER_MAXROOMROLLOFFFACTOR;
            p.flAirAbsorptionHF = props.air_absorption_hf * 100.0f - 100.0f;
            if (p.flAirAbsorptionHF < EAXLISTENER_MINAIRABSORPTIONHF)
                p.flAirAbsorptionHF = EAXLISTENER_MINAIRABSORPTIONHF;
            else if (p.flAirAbsorptionHF > EAXLISTENER_MAXAIRABSORPTIONHF)
                p.flAirAbsorptionHF = EAXLISTENER_MAXAIRABSORPTIONHF;
            p.flHFReference = props.hf_reference * 19000.0f + 1000.0f;
            if (p.flHFReference < EAXLISTENER_MINHFREFERENCE)
                p.flHFReference = EAXLISTENER_MINHFREFERENCE;
            else if (p.flHFReference > EAXLISTENER_MAXHFREFERENCE)
                p.flHFReference = EAXLISTENER_MAXHFREFERENCE;
            p.flLFReference = props.lf_reference * 980.0f + 20.0f;
            if (p.flLFReference < EAXLISTENER_MINLFREFERENCE)
                p.flLFReference = EAXLISTENER_MINLFREFERENCE;
            else if (p.flLFReference > EAXLISTENER_MAXLFREFERENCE)
                p.flLFReference = EAXLISTENER_MAXLFREFERENCE;
            p.vReflectionsPan.x = props.reflections_pan.x;
            p.vReflectionsPan.y = props.reflections_pan.y;
            p.vReflectionsPan.z = props.reflections_pan.z;
            p.vReverbPan.x = props.reverb_pan.x;
            p.vReverbPan.y = props.reverb_pan.y;
            p.vReverbPan.z = props.reverb_pan.z;
            listener->SetEAX3Property(DSPROPERTY_EAXLISTENER_ALLPARAMETERS, &p, sizeof(p));
            last_time = time;
        }
    }
    if (prev_sector)
        prev_sector->sct_flags &= ~SCTF_SOUND_CHANGED;
    sector->sct_flags &= ~SCTF_SOUND_CHANGED;
}

// FUNCTION: LS3DF 0x1004b0f0
// FUNCTION: LS3DF11 0x10049050
LS3D_RESULT I3D_scene::SetAnimation(I3D_animation_set *set, uint index, float blend, I3D_ANIMOPTIONS options)
{
    if (index >= I3D_MAX_ANIMS)
        return I3DERR_INVALIDPARAMS;
    if (!ipol_set) {
        ipol_set = new I3D_IPolSet(this);
        if (!ipol_set) {
            dbgPrintf("!! Out of memory  I3D_scene::SetAnimation()");
            return I3DERR_OUTOFMEM;
        }
    }
    return ipol_set->SetAnimation(set, index, blend, options);
}

// FUNCTION: LS3DF 0x1004b1b0
// FUNCTION: LS3DF11 0x10049110
I3D_animation_set *I3D_scene::GetAnimationSet(uint index) const
{
    if (index >= I3D_MAX_ANIMS)
        return NULL;
    if (!ipol_set)
        return NULL;
    return ipol_set->anims[index].set;
}

// FUNCTION: LS3DF 0x1004b1e0
// FUNCTION: LS3DF11 0x10049140
void I3D_scene::StopAnimation(uint index)
{
    if (index >= I3D_MAX_ANIMS)
        return;
    if (!ipol_set)
        return;
    ipol_set->anims[index].on = false;
}

// FUNCTION: LS3DF 0x1004b210
// FUNCTION: LS3DF11 0x10049170
LS3D_RESULT I3D_scene::SetAnimBlend(uint index, float blend)
{
    if (index >= I3D_MAX_ANIMS)
        return I3DERR_INVALIDPARAMS;
    I3D_IPolSet *ips = ipol_set;
    if (!ips)
        return I3DERR_OBJECTNOTFOUND;
    float b = blend;
    if (blend < 0.0f)
        b = 0.0f;
    else if (blend > 1.0f)
        b = 1.0f;
    ips->anims[index].blend = b;
    ips->changed = true;
    return I3D_OK;
}

// FUNCTION: LS3DF 0x1004b290
// FUNCTION: LS3DF11 0x100491f0
float I3D_scene::GetAnimBlend(uint index) const
{
    if (index >= I3D_MAX_ANIMS)
        return 0.0f;
    if (!ipol_set)
        return 0.0f;
    return ipol_set->anims[index].blend;
}

// FUNCTION: LS3DF 0x1004b2d0
// FUNCTION: LS3DF11 0x10049230
LS3D_RESULT I3D_scene::SetAnimTime(uint index, int time)
{
    if (index >= I3D_MAX_ANIMS)
        return I3DERR_INVALIDPARAMS;
    I3D_IPolSet *ips = ipol_set;
    if (!ips)
        return I3DERR_OBJECTNOTFOUND;
    ips->anims[index].time = time;
#if ENGINE_VERSION >= 3950
    ips->anims[index].last_time = time;
#endif
    ips->changed = true;
    return I3D_OK;
}

// FUNCTION: LS3DF 0x1004b310
// FUNCTION: LS3DF11 0x10049270
int I3D_scene::GetAnimTime(uint index) const
{
    if (index >= I3D_MAX_ANIMS)
        return 0;
    if (!ipol_set)
        return 0;
    return ipol_set->anims[index].time;
}

// FUNCTION: LS3DF 0x1004b340
// FUNCTION: LS3DF11 0x100492a0
bool I3D_scene::AnimIsOn(uint index) const
{
    if (index >= I3D_MAX_ANIMS)
        return false;
    if (!ipol_set)
        return false;
    return ipol_set->anims[index].on;
}

// FUNCTION: LS3DF 0x1004b370
// FUNCTION: LS3DF11 0x100492d0
int I3D_scene::NumInterpolators() const
{
    if (!ipol_set)
        return 0;
    return ipol_set->interpolators.size();
}

// FUNCTION: LS3DF 0x1004b390
// FUNCTION: LS3DF11 0x100492f0
I3D_interpolator *const *I3D_scene::GetInterpolators() const
{
    if (!ipol_set)
        return NULL;
    return &ipol_set->interpolators[0];
}

inline float I3D_scene::GetWSRangeX() const
{
    return ws_range_x;
}

inline float I3D_scene::GetWSRangeY() const
{
    return ws_range_y;
}

// Rain, or snow with WSF_SNOW; the other flags but WSF_ON are reset.
// FUNCTION: LS3DF 0x1004b3b0
// FUNCTION: LS3DF11 0x10049310
void I3D_scene::WeatherSystemReset()
{
    uint on = ws_flags & WSF_ON;
    if (ws_flags & WSF_SNOW) {
        ws_flags = WSF_SNOW;
        ws_density = .002f;
        ws_size = .3f;
        ws_speed = .15f;
    } else {
        ws_flags = 0;
        ws_density = .025f;
        ws_size = 1.5f;
        ws_speed = .03f;
    }
    ws_flags |= on | WSF_SECTOR_TEST | WSF_DUMMY_TEST;
    ws_range_x = 25.0f;
    ws_range_y = 12.0f;
    ws_count = 1000;
    ws_unknown_2c4 = 3000;
    ws_wind = S_vector(0.0f, -1.0f, 0.0f) * RotateZMatrix(.2f);
    ws_color = 0x80606060;
    ws_color_2 = 0x606060;
    ws_dir = ws_wind;
    ws_matrix.SetDir(ws_dir);
    ws_range = (float)sqrt(GetWSRangeX() * GetWSRangeX() + GetWSRangeY() * GetWSRangeY());
    ws_elements.reset();
}

// The dummy's box in world space: its center and radius, three of its faces as planes and its edges' lengths. A free
// function despite its name, as PS2's signature has it (m_PrepareDummyStruct__FP12DUMMY_STRUCTP9I3D_dummy). The
// corners next to v[1] are an array: the original's frame has them in a row between v_max and v_min. The planes are
// temporaries of S_plane's three-point constructor, as PS2 builds them. The radius through Magnitude2(): the original
// squares half's members from memory, as an inlined method does.
// FUNCTION: LS3DF 0x1004b510
// FUNCTION: LS3DF11 0x10049470
void m_PrepareDummyStruct(DUMMY_STRUCT *ds, I3D_dummy *dummy)
{
    S_matrix m = dummy->GetMatrix();
    ds->dummy = dummy;
    ds->update_count = dummy->m_UpdateCount;
    const I3D_bbox &bb = dummy->bbox;
    S_vector v_max = bb.max * m;
    S_vector v_min = bb.min * m;
    S_vector v[3];
    v[0] = S_vector(bb.min.x, bb.max.y, bb.min.z) * m;
    v[1] = S_vector(bb.max.x, bb.max.y, bb.min.z) * m;
    v[2] = S_vector(bb.max.x, bb.min.y, bb.min.z) * m;
    S_vector half = (v_max - v_min) * .5f;
    ds->center = v_min + half;
    ds->radius_2 = half.Magnitude2();
    ds->planes[0] = S_plane(v[2], v[1], v[0]);
    ds->planes[1] = S_plane(v[2], v_max, v[1]);
    ds->planes[2] = S_plane(v[1], v_max, v[0]);
    ds->size[0] = (v[1] - v_max).Magnitude();
    ds->size[1] = (v[0] - v[1]).Magnitude();
    ds->size[2] = (v[1] - v[2]).Magnitude();
}

// FUNCTION: LS3DF 0x1004bbc0
// FUNCTION: LS3DF11 0x10049b20
void I3D_scene::WeatherSystemAddDummy(I3D_dummy *dummy)
{
    if (dummy->m_FrmFlags & FRMFLAGS_WEATHER)
        return;
    for (int i = ws_dummies.size(); i--; ) {
        if (ws_dummies[i].dummy == dummy)
            return;
    }
    DUMMY_STRUCT ds;
    m_PrepareDummyStruct(&ds, dummy);
    ws_dummies.push_back(ds);
    dummy->m_FrmFlags |= FRMFLAGS_WEATHER;
}

// FUNCTION: LS3DF 0x1004bc30
// FUNCTION: LS3DF11 0x10049b90
void I3D_scene::WeatherSystemDelDummy(I3D_dummy *dummy)
{
    for (int i = ws_dummies.size(); i--; ) {
        if (ws_dummies[i].dummy == dummy) {
            ws_dummies.erase(i);
            break;
        }
    }
    dummy->m_FrmFlags &= ~FRMFLAGS_WEATHER;
}

// FUNCTION: LS3DF 0x1004bcc0
// FUNCTION: LS3DF11 0x10049c20
uint I3D_scene::WeatherSystemGetDummyCnt()
{
    return ws_dummies.size();
}

// FUNCTION: LS3DF 0x1004bcd0
// FUNCTION: LS3DF11 0x10049c30
DUMMY_STRUCT *I3D_scene::WeatherSystemGetDumies()
{
    return &ws_dummies[0];
}

// Both particle colors with each channel doubled and clamped, the alpha kept, for a color op that can't modulate by 2
// (PC only: PS2 writes the colors as they are). The helper's form is a guess: m_UpdateWeatherSystem's symbol numbers
// need its variables, and SetWeatherSystemParam compiles alike with it.
static inline void DoubleColors(const uint &c1, const uint &c2, uint &d1, uint &d2)
{
    uint a = c1 & 0xff000000;
    uint r = (c1 >> 15) & 0x1fe;
    if (r > 0xff)
        r = 0xff;
    uint g = (c1 >> 7) & 0x1fe;
    if (g > 0xff)
        g = 0xff;
    uint b = (c1 & 0xff) << 1;
    if (b > 0xff)
        b = 0xff;
    d1 = r << 16 | g << 8 | b | a;
    a = c2 & 0xff000000;
    r = (c2 >> 15) & 0x1fe;
    if (r > 0xff)
        r = 0xff;
    g = (c2 >> 7) & 0x1fe;
    if (g > 0xff)
        g = 0xff;
    b = (c2 & 0xff) << 1;
    if (b > 0xff)
        b = 0xff;
    d2 = r << 16 | g << 8 | b | a;
}

// The floats come as their bits. A new color is written into the particles' vertices (doubled where the color op can't
// modulate by 2), a new size, speed or kind gives every particle its shape again. The mode is a switch (dec, je,
// dec, je), the color test's plain branch is the else (out of line) and the alpha is taken first, as in
// m_UpdateWeatherSystem: with these this and the other registers are the original's.
// Not matching yet in 1.1: its inlined Lock keeps the buffer in eax where it is locked already and copies it to ebp
// for the call (ours: in ebp throughout).
// FUNCTION: LS3DF 0x1004bce0
// FUNCTION: LS3DF11 0x10049c40
void I3D_scene::SetWeatherSystemParam(WS_PARAM param, uint value)
{
    int update;
    switch (param) {
    case WS_PARAM_ON:
        if (value)
            ws_flags |= WSF_ON;
        else
            ws_flags &= ~WSF_ON;
        return;
    case WS_PARAM_SECTOR_TEST:
        if (value)
            ws_flags |= WSF_SECTOR_TEST;
        else
            ws_flags &= ~WSF_SECTOR_TEST;
        return;
    case WS_PARAM_DUMMY_TEST:
        if (value)
            ws_flags |= WSF_DUMMY_TEST;
        else
            ws_flags &= ~WSF_DUMMY_TEST;
        return;
    case WS_PARAM_COLOR:
        update = 1;
        ws_color = value;
        break;
    case WS_PARAM_COLOR_2:
        update = 1;
        ws_color_2 = value;
        break;
    case WS_PARAM_DENSITY:
        ws_density = I3DIntAsFloat(value) * .001f;
        return;
    case WS_PARAM_SIZE:
        ws_size = I3DIntAsFloat(value);
        update = 2;
        break;
    case WS_PARAM_RANGE_X:
        ws_range_x = I3DIntAsFloat(value);
        ws_range = (float)sqrt(GetWSRangeX() * GetWSRangeX() + GetWSRangeY() * GetWSRangeY());
        return;
    case WS_PARAM_RANGE_Y:
        ws_range_y = I3DIntAsFloat(value);
        ws_range = (float)sqrt(GetWSRangeX() * GetWSRangeX() + GetWSRangeY() * GetWSRangeY());
        return;
    case WS_PARAM_SPEED:
        ws_speed = I3DIntAsFloat(value) * .5f;
        update = 2;
        break;
    case WS_PARAM_COUNT:
        ws_count = value;
        if (MaxWECnt < ws_count) {
            MaxWECnt = ws_count;
            cVBMan.m_Free(WSComplVBStr);
            memset(&WSComplVBStr, 0, sizeof(WSComplVBStr));
        }
        if (ws_elements.size() > ws_count)
            ws_elements.used_size = ws_count;
        return;
    case WS_PARAM_WIND_X:
        ws_wind.x = I3DIntAsFloat(value);
        return;
    case WS_PARAM_WIND_Y:
        ws_wind.y = I3DIntAsFloat(value);
        return;
    case WS_PARAM_WIND_Z:
        ws_wind.z = I3DIntAsFloat(value);
        return;
    case WS_PARAM_SNOW:
        if (value == 1)
            ws_flags |= WSF_SNOW;
        else
            ws_flags &= ~WSF_SNOW;
        update = 2;
        break;
    case WS_PARAM_MODE:
        switch (value) {
        case 2:
            ws_flags |= WSF_MODE_2;
            break;
        case 1:
            ws_flags |= WSF_MODE_1;
            break;
        default:
            ws_flags &= ~(WSF_MODE_1 | WSF_MODE_2);
        }
        return;
    default:
        return;
    }
    switch (update) {
    case 2: {
        int i = ws_elements.size();
        if (i) {
            WE_STRUCT *e = &ws_elements[0];
            for (; i--; e++) {
                S_matrix m = RotateZMatrix(e->angle);
                e->v[1] = S_vector(-ws_speed, 0.0f, 0.0f) * m;
                e->v[2] = S_vector(ws_speed, 0.0f, 0.0f) * m;
                if (ws_flags & WSF_SNOW) {
                    e->v[0] = S_vector(0.0f, 0.0f, -ws_size / 2.0f) * m;
                    e->v[3] = S_vector(0.0f, 0.0f, ws_size / 2.0f) * m;
                } else {
                    e->v[0] = S_vector(0.0f, 0.0f, -ws_size) * m;
                    e->v[3] = S_vector(0.0f, 0.0f, ws_size / 6.0f) * m;
                }
            }
        }
    } break;
    case 1:
        if (WSComplVBStr.vb) {
            uint color, color_2;
            if (m_ProblemFlags & PROBLEM_NO_MODULATE2X) {
                DoubleColors(ws_color, ws_color_2, color, color_2);
            } else {
                color = ws_color;
                color_2 = ws_color_2;
            }
            WS_VERTEX *v = (WS_VERTEX *)WSComplVBStr.buffer->m_Lock(WSComplVBStr.base, BUFFER_LOCK_FLAGS);
            for (uint i = ws_count; i--; v += 12) {
                v[0].color = color_2;
                v[1].color = color_2;
                v[2].color = color;
                v[3].color = color_2;
                v[4].color = color_2;
                v[5].color = color;
                v[6].color = color_2;
                v[7].color = color_2;
                v[8].color = color;
                v[9].color = color_2;
                v[10].color = color_2;
                v[11].color = color;
            }
            WSLastScene = this;
        }
        break;
    }
}

// The floats are returned as their bits
// FUNCTION: LS3DF 0x1004c4d0
// FUNCTION: LS3DF11 0x1004a390
uint I3D_scene::GetWeatherSystemParam(WS_PARAM param)
{
    switch (param) {
    case WS_PARAM_ON:
        return ws_flags & WSF_ON;
    case WS_PARAM_SECTOR_TEST:
        return ws_flags & WSF_SECTOR_TEST;
    case WS_PARAM_DUMMY_TEST:
        return ws_flags & WSF_DUMMY_TEST;
    case WS_PARAM_COLOR:
        return ws_color;
    case WS_PARAM_COLOR_2:
        return ws_color_2;
    case WS_PARAM_DENSITY:
        return I3DFloatAsInt(ws_density * 1000.0f);
    case WS_PARAM_SIZE:
        return I3DFloatAsInt(ws_size);
    case WS_PARAM_RANGE_X:
        return I3DFloatAsInt(ws_range_x);
    case WS_PARAM_RANGE_Y:
        return I3DFloatAsInt(ws_range_y);
    case WS_PARAM_SPEED:
        return I3DFloatAsInt(ws_speed * 2.0f);
    case WS_PARAM_COUNT:
        return ws_count;
    case WS_PARAM_WIND_X:
        return I3DFloatAsInt(ws_wind.x);
    case WS_PARAM_WIND_Y:
        return I3DFloatAsInt(ws_wind.y);
    case WS_PARAM_WIND_Z:
        return I3DFloatAsInt(ws_wind.z);
    case WS_PARAM_SNOW:
        // An if, as the mode's: VC6 narrows the test to the flags' low byte and then turns it into a shift of that
        // byte (movzx), where (ws_flags & WSF_SNOW) != 0 shifts the dword
        if (ws_flags & WSF_SNOW)
            return 1;
        return 0;
    case WS_PARAM_MODE:
        if (ws_flags & WSF_MODE_1)
            return 1;
        if (ws_flags & WSF_MODE_2)
            return 2;
        return 0;
    }
    return (uint)-1;
}

inline float I3D_camera::GetAspectRatio() const
{
    return aspect_ratio;
}

// The particles in a box around the camera: they fall with the wind (rain, turned by the camera's movement) or sway
// (snow), come back at a random place in the box when they leave it, and are written into the vertex buffer where
// they are in view, outside the near sectors and the dummies' regions. Spellings that matched: the snow's rotation
// through a matrix local, the loops' bounds (for (int i = ws_count; i > num; i--)), the alpha masked before the
// doubled color, the time converted inside the particle loop (VC6 hoists it), the sway's double factors, the regions'
// f < 0.0f || f > size and d.Square() >= range * range, the rain's blend in PS2's order with t clamped by windows.h's
// min (one definition of t: its FPU candidate then comes after the products', which keeps them on the stack, as in
// 3.76's code), the aspect ratio through a by-value getter (its result's FPU move delays the camera's flag test so
// C2 folds its split load back), the direction through GetWorldDir (the Xbox build calls it here), and as PS2 has them
// the near sector test's difference in a vector of its own (copied into one, as d and pos are) and the two dot
// products as d.Dot(cam_dir) (its inlined VU0 Dot loads d as the object).
// The two dot products add the x term first by d.x's and cam_dir.x's symbol numbers, which need the colors doubled
// through DoubleColors (its variables) and eight named locals more than the code shows. Which eight is a guess among
// equal sets: tick, the magnitude of the camera's move, the particle count, the near sector count, the two sectors
// GetSector finds, the dummy and the matrix reference (PS2, whose frame lists every named vector and which reloads
// pCurrentCamera after each call, rules out vectors and a camera pointer).
// FUNCTION: LS3DF 0x1004c660
// FUNCTION: LS3DF11 0x1004a520
void I3D_scene::m_UpdateWeatherSystem()
{
    if (!(ws_flags & WSF_ON) || !(primary_sector->sct_flags & SCTF_VISIBLE) || !ws_count) {
        CurrentWECnt = 0;
        return;
    }
    static int LastUpdateTime = driverTickTime;
    int tick = driverTickTime;
    uint time = tick - LastUpdateTime;
    LastUpdateTime = tick;
    CurrentWECnt = 0;
    float cos_fov = (float)cos((float)sqrt(pCurrentCamera->GetAspectRatio() * pCurrentCamera->GetAspectRatio() + 1.0f) *
        pCurrentCamera->GetFOV() * .5f);
    S_vector cam_pos = pCurrentCamera->GetWorldPos();
    S_vector cam_dir = pCurrentCamera->GetWorldDir();
    static S_vector CamOldPos = pCurrentCamera->GetWorldPos();
    S_vector cam_move = cam_pos - CamOldPos;
    S_vector move = CamOldPos - cam_pos;
    move.y = 0.0f;
    cam_move.Normalize();
    CamOldPos = cam_pos;
    if (ws_flags & WSF_SNOW) {
        S_matrix m = RotateYMatrix(driverTickTime * .0007f);
        ws_dir = ws_wind * m;
    } else {
        S_vector dir;
        float len = move.Magnitude2();
        if (!IsMrgZeroLess(len)) {
            dir = ws_wind * (float)time * ws_density + move;
            dir.Normalize();
        } else
            dir = ws_wind;
        if (!IsMrgZeroLess((ws_dir - dir).Magnitude2())) {
            float t = min(1.0f, time * .01f);
            ws_dir = dir * t + ws_dir * (1.0f - t);
        }
    }
    S_vector tail = -ws_dir * ws_size;
    ws_matrix.SetDir(ws_dir);
    if (!WSComplVBStr.vb || ws_count > MaxWECnt) {
        MaxWECnt = ws_count;
        if (WSComplVBStr.vb) {
            cVBMan.m_Free(WSComplVBStr);
            memset(&WSComplVBStr, 0, sizeof(WSComplVBStr));
        }
        if (!cVBMan.m_Alloc(D3DFVF_XYZ | D3DFVF_DIFFUSE | D3DFVF_TEX1, D3DUSAGE_WRITEONLY, sizeof(WS_VERTEX),
                ws_count * 12, WSComplVBStr, VF_LVERTEX, false)) {
            dbgPrintf("WeatherSystem ERROR !!! VB creating !");
            return;
        }
        WSLastScene = NULL;
    }
    int num = ws_elements.size();
    if (num < ws_count) {
        ws_elements.reserve(ws_count);
        for (int i = ws_count; i > num; i--) {
            WE_STRUCT e;
            e.pos = cam_pos - S_vector(ws_range_x, ws_range_y, ws_range_x);
            e.pos.x += RandFloat() * ws_range_x * 2.0f;
            e.pos.y += RandFloat() * ws_range_y * 2.0f;
            e.pos.z += RandFloat() * ws_range_x * 2.0f;
            e.min_y = cam_pos.y - ws_range_y;
            e.angle = RandFloat() * PI;
            S_matrix m = RotateZMatrix(e.angle);
            e.v[1] = S_vector(-ws_speed, 0.0f, 0.0f) * m;
            e.v[2] = S_vector(ws_speed, 0.0f, 0.0f) * m;
            if (ws_flags & WSF_SNOW) {
                e.v[0] = S_vector(0.0f, 0.0f, -ws_size / 2.0f) * m;
                e.v[3] = S_vector(0.0f, 0.0f, ws_size / 2.0f) * m;
            } else {
                e.v[0] = S_vector(0.0f, 0.0f, -ws_size) * m;
                e.v[3] = S_vector(0.0f, 0.0f, ws_size / 6.0f) * m;
            }
            e.phase = (uint)(RandFloat() * 4294967295.0f);
            ws_elements.push_back(e);
        }
    }
    WS_VERTEX *v = (WS_VERTEX *)WSComplVBStr.buffer->m_Lock(WSComplVBStr.base, BUFFER_LOCK_FLAGS);
    if (WSLastScene != this) {
        uint color, color_2;
        if (m_ProblemFlags & PROBLEM_NO_MODULATE2X) {
            DoubleColors(ws_color, ws_color_2, color, color_2);
        } else {
            color = ws_color;
            color_2 = ws_color_2;
        }
        WS_VERTEX *p = v;
        for (uint i = ws_count; i--; p += 12) {
            p[0].color = color_2;
            p[1].color = color_2;
            p[2].color = color;
            p[3].color = color_2;
            p[4].color = color_2;
            p[5].color = color;
            p[6].color = color_2;
            p[7].color = color_2;
            p[8].color = color;
            p[9].color = color_2;
            p[10].color = color_2;
            p[11].color = color;
            p[0].u = 0.0f;
            p[0].v = 0.0f;
            p[1].u = 1.0f;
            p[1].v = 0.0f;
            p[2].u = .5f;
            p[2].v = .5f;
            p[3].u = 1.0f;
            p[3].v = 0.0f;
            p[4].u = 1.0f;
            p[4].v = 1.0f;
            p[5].u = .5f;
            p[5].v = .5f;
            p[6].u = 1.0f;
            p[6].v = 1.0f;
            p[7].u = 0.0f;
            p[7].v = 1.0f;
            p[8].u = .5f;
            p[8].v = .5f;
            p[9].u = 0.0f;
            p[9].v = 1.0f;
            p[10].u = 0.0f;
            p[10].v = 0.0f;
            p[11].u = .5f;
            p[11].v = .5f;
        }
        WSLastScene = this;
    }
    float density = ws_density;
    WSNearSectorList.reset();
    if (ws_flags & WSF_SECTOR_TEST) {
        WSNearSectorList.reserve(num_sectors);
        I3D_sector *sct = sectors;
        for (int i = num_sectors; i--; sct = sct->next_in_scene) {
            if (!(sct->m_FrmFlags & FRMFLAGS_HR_BOUND_W_VALID))
                sct->UpdateHRBoundVolW();
            I3D_bsphere bs = sct->m_HRBoundVolW.bsphere;
            S_vector dist = cam_pos - bs.pos;
            if (dist.Magnitude2() < (bs.radius + ws_range) * (bs.radius + ws_range))
                WSNearSectorList.push_back(sct);
        }
    }
    WE_STRUCT *e = &ws_elements[0];
    uint count = ws_count;
    for (uint i = count; i--; e++) {
        S_vector pos = e->pos + ws_wind * (float)time * density;
        S_vector d = pos - cam_pos;
        if (pos.y <= e->min_y || d.Magnitude2() >= ws_range * ws_range) {
            pos = cam_pos - S_vector(ws_range_x, ws_range_y, ws_range_x);
            pos.x += RandFloat() * ws_range_x * 2.0f;
            pos.y += RandFloat() * ws_range_y * 2.0f;
            pos.z += RandFloat() * ws_range_x * 2.0f;
            e->min_y = cam_pos.y - ws_range_y;
            d = pos - cam_pos;
        }
        if (ws_flags & WSF_SNOW) {
            pos.x -= sin((e->phase + driverTickTime) * .002f) * .004f;
            pos.z += sin((e->phase + driverTickTime + 500) * .002f) * .004f;
        }
        e->pos = pos;
        if (d.Dot(cam_dir) <= 0.0f)
            continue;
        d.Normalize();
        if (d.Dot(cam_dir) <= cos_fov)
            continue;
        S_vector pos2 = pos + tail;
        // A hidden particle's min_y above any position: it starts again at a random place next frame
        int num_near = WSNearSectorList.size();
        if (num_near > 0) {
            I3D_sector *sct = GetSector(pos, &WSNearSectorList[0], WSNearSectorList.size());
            if (sct != primary_sector) {
                e->min_y = 1e6f;
                continue;
            }
            I3D_sector *sct2 = GetSector(pos2, &WSNearSectorList[0], WSNearSectorList.size());
            if (sct2 != primary_sector) {
                e->min_y = 1e6f;
                continue;
            }
        }
        if (ws_flags & WSF_DUMMY_TEST) {
            int j;
            for (j = ws_dummies.size(); j--; ) {
                DUMMY_STRUCT &ds = ws_dummies[j];
                I3D_dummy *dummy = ds.dummy;
                if (ds.update_count != dummy->m_UpdateCount)
                    m_PrepareDummyStruct(&ds, dummy);
                if ((ds.center - pos).Magnitude2() > ds.radius_2 && (ds.center - pos2).Magnitude2() > ds.radius_2)
                    continue;
                float f = ds.planes[0].normal.Dot(pos) + ds.planes[0].d;
                if (!(f < 0.0f || f > ds.size[0])) {
                    f = ds.planes[1].normal.Dot(pos) + ds.planes[1].d;
                    if (!(f < 0.0f || f > ds.size[1])) {
                        f = ds.planes[2].normal.Dot(pos) + ds.planes[2].d;
                        if (!(f < 0.0f || f > ds.size[2]))
                            break;
                    }
                }
                f = ds.planes[0].normal.Dot(pos2) + ds.planes[0].d;
                if (!(f < 0.0f || f > ds.size[0])) {
                    f = ds.planes[1].normal.Dot(pos2) + ds.planes[1].d;
                    if (!(f < 0.0f || f > ds.size[1])) {
                        f = ds.planes[2].normal.Dot(pos2) + ds.planes[2].d;
                        if (!(f < 0.0f || f > ds.size[2]))
                            break;
                    }
                }
            }
            if (j >= 0) {
                e->min_y = 1e6f;
                continue;
            }
        }
        const S_matrix &mat = ws_matrix;
        S_vector c0 = e->v[0] * mat + pos;
        S_vector c1 = e->v[1] * ws_matrix + pos;
        S_vector c2 = e->v[2] * ws_matrix + pos;
        S_vector c3 = e->v[3] * ws_matrix + pos;
        v[0].pos = c1;
        v[1].pos = c0;
        v[2].pos = pos;
        v[3].pos = c0;
        v[4].pos = c2;
        v[5].pos = pos;
        v[6].pos = c2;
        v[7].pos = c3;
        v[8].pos = pos;
        v[9].pos = c3;
        v[10].pos = c1;
        v[11].pos = pos;
        v += 12;
        CurrentWECnt++;
    }
}

// The particles m_UpdateWeatherSystem wrote, in the primary sector's fog, untextured rain or textured snow
// FUNCTION: LS3DF 0x1004ddd0
// FUNCTION: LS3DF11 0x1004bc60
void I3D_scene::m_RenderWeatherSystem()
{
    if (!CurrentWECnt || !(ws_flags & WSF_ON))
        return;
    I3D_light *fog = primary_sector->fog_light;
    if (fog && renderState[RS_FOG]) {
        switch (fog->ltype) {
        case I3DLIGHT_FOG: {
            float end = pCurrentCamera->fcp * fog->range_f;
            float start = end * fog->range_n;
            setNewFogState(TRUE, FOGTYPE_LINEAR, start, end, 0xff000000 | FloatToInt(fog->diffuse.x * 255.0f) << 16 |
                FloatToInt(fog->diffuse.y * 255.0f) << 8 | FloatToInt(fog->diffuse.z * 255.0f));
        } break;
        case I3DLIGHT_POINTAMBIENT:
            setNewFogState(TRUE, FOGTYPE_EXP, fog->near_range, 0.0f, 0xff000000 | FloatToInt(fog->diffuse.x * 255.0f) << 16 |
                FloatToInt(fog->diffuse.y * 255.0f) << 8 | FloatToInt(fog->diffuse.z * 255.0f));
            break;
        case I3DLIGHT_POINTFOG:
            setNewFogState(TRUE, FOGTYPE_EXP2, fog->near_range, 0.0f, 0xff000000 | FloatToInt(fog->diffuse.x * 255.0f) << 16 |
                FloatToInt(fog->diffuse.y * 255.0f) << 8 | FloatToInt(fog->diffuse.z * 255.0f));
            break;
        }
    }
    setNewColorOp(m_Modulate2X);
    setNewAlphaOp(D3DTOP_MODULATE);
    setNewColorOp1(D3DTOP_DISABLE);
    setNewClipState(TRUE);
    setNewAlphaState(ALPHASTATE_BLEND);
    setNewBlendState(BLENDSTATE_ALPHA);
    if (ws_flags & WSF_SNOW && pSnowTexture)
        m_pD3DDevice8->SetTexture(0, pSnowTexture->m_pD3DTexture8);
    else
        m_pD3DDevice8->SetTexture(0, NULL);
    m_pD3DDevice8->SetRenderState(D3DRS_ZWRITEENABLE, FALSE);
    setNewCullState(D3DCULL_NONE);
    pGlobalIGraph->SetWorldMatrix(IdentityMatrix);
    SetVertexFormat(VF_LVERTEX);
    m_pD3DDevice8->SetStreamSource(0, WSComplVBStr.vb, sizeof(WS_VERTEX));
    m_pD3DDevice8->DrawPrimitive(D3DPT_TRIANGLELIST, WSComplVBStr.base, CurrentWECnt * 4);
    m_pD3DDevice8->SetRenderState(D3DRS_ZWRITEENABLE, TRUE);
}

// Whether the frame's bounding sphere is inside the camera's view
// FUNCTION: LS3DF 0x1004e550
// FUNCTION: LS3DF11 0x1004c3e0
bool I3D_scene::TestVisibility(I3D_frame *frame, I3D_camera *cam)
{
    if (!frame || !cam)
        return false;
    const I3D_bvolume *bvol;
    if (frame->GetType() == FRAME_VISUAL) {
        I3D_visual *vis = (I3D_visual *)frame;
        bvol = &vis->GetWBoundVolume();
    } else {
        if (!(frame->m_FrmFlags & FRMFLAGS_HR_BOUND_W_VALID))
            frame->UpdateHRBoundVolW();
        bvol = &frame->m_HRBoundVolW;
    }
    float r = bvol->bsphere.radius;
    const S_vector &pos = bvol->bsphere.pos;
    const D3DVECTOR *n = cam->VFnormals;
    float d = n[0].x * pos.x + n[0].y * pos.y + n[0].z * pos.z + cam->VFds[0];
    if (d + r < cam->ncp)
        return false;
    if (d - r > cam->fcp)
        return false;
    r = -r;
    if (n[1].x * pos.x + n[1].y * pos.y + n[1].z * pos.z + cam->VFds[1] < r)
        return false;
    if (n[2].x * pos.x + n[2].y * pos.y + n[2].z * pos.z + cam->VFds[2] < r)
        return false;
    if (n[3].x * pos.x + n[3].y * pos.y + n[3].z * pos.z + cam->VFds[3] < r)
        return false;
    if (n[4].x * pos.x + n[4].y * pos.y + n[4].z * pos.z + cam->VFds[4] < r)
        return false;
    return true;
}

// m_UpdateSoundProperties last_time guard: original byte tests/stores at 0x1004ab5d/0x1004ab6e.
// GLOBAL: LS3DF 0x101b4e74
// S28
