#pragma once

#include "I3D/I3d_common.h"
#include "I3D/frames/I3d_target.h"
#include "I3D/visuals/I3d_shadow.h"
#include "I3D/visuals/I3d_shadow_visual.h"

// The shadows' visuals whose receivers the rendering has to clip this frame and what it calls for them (I3d_shadow.cpp),
// the same for the projectors, and the visuals a projector or shadow falls on (I3d_projector.cpp; the names are guesses)
extern C_list<ShadowVisual *> ShadowVisualQueue;
void ProcessShadows();
void ProcessProjectors();
// The receivers a shadow or a projector takes at most
#define MAX_SHADOW_RECEIVERS 512
extern I3D_visual *ShadowReceivers[MAX_SHADOW_RECEIVERS];

// render.cpp
extern I3D_scene *pCurrentScene;
// The distances' scale for the current camera's field of view and its square (PS2 names). Declared before
// AddFGHlpStruct, which hashes to the same .bss bucket: the global declared last comes first.
extern float FOVDistCorrection;
extern float FOVDistCorrection2;
extern ADD_FG_HELP_STRUCT AddFGHlpStruct;
extern ADD_PRTE_HELP_STRUCT AddPrtEHlpStruct;
extern bool renderCameraChanged;
// 3.76's type for RSLodQuality, 12 bytes in both engines' layouts; the code stores it as an int and reads it as a
// float (its other members are unknown)
union CONVERT_UNION {
    float f;
    int i;
    uchar unknown_0[12];
};
extern CONVERT_UNION RSLodQuality;
int GetObjectLOD(I3D_object *obj, const float &dist_2);

// What the rendering calls in other files (PS2 names but the particles' visual's, a guess; the particles' functions
// aren't PS2's): the scene's portals and occluders, which decide the sectors' visuals to render, and the particles'
// renderer, a visual of the particles' file that renders AddPrtEHlpStruct
void ProcessPortals(I3D_scene *scene);
void ProcessOccluders(I3D_scene *scene);
LS3D_RESULT InitParticle();
void CloseParticle();
extern I3D_visual *pPERender;

// The particles' renderer's (I3d_particle.cpp, which declares the class)
// SYNTHETIC: LS3DF 0x1003cc80
// SYNTHETIC: LS3DF11 0x1003b1c0
// I3D_particle_element_render::`scalar deleting destructor'

// I3d_occluder.cpp (PS2 names), for the portals' processing: the sectors' lists of occluders, made again where the
// scene's ring changed, and the volumes of a sector's occluders, which hide the portals behind them
void OCCL_UpdateOcclLists(I3D_scene *scene);
void OCCL_PrepareSector2(I3D_sector *sector);

// I3d_driver.cpp: counts the frames rendered (a frame's m_RenderNumber is its value when the frame was last rendered),
// and its previous value
extern uint RenderNumber;
extern uint RenderNumberMinus1;

// The files' versions the loaders take
#define I3D_4DS_VERSION 29
#define I3D_5DS_VERSION 20
#define I3D_6DS_VERSION 2

// Load.cpp (PS2 names): the loaders of the Open functions, a hierarchy's (.4ds) into a model or a scene's primary
// sector, an animation set's (.5ds) and a shadow's (.6ds); the progress the 4ds loader reports; and the frames and
// materials loaded so far, by their 1-based index in the file, and the number of animations the file says it has
LS3D_RESULT LoadHierarchy(const char *file_name, uint flags, I3D_LOAD_CB_PROC *cb, void *context, I3D_frame *root);
LS3D_RESULT LoadAnimation(const char *file_name, uint flags, I3D_LOAD_CB_PROC *cb, void *context,
    I3D_animation_set *set);
LS3D_RESULT LoadShadow(const char *file_name, uint flags, I3D_LOAD_CB_PROC *cb, void *context, ShadowDef *def);
void LoadProgress(float p);
extern I3D_frame *LoadFramy[10000];
extern int LoadFramu;
extern I3D_material *LoadMaterialy[5000];
extern int LoadMaterialu;
extern int LoadAnimCount;

// load4ds.cpp (PS2 names but LoadShadowImage, its message's): the file being loaded, its error, and the targets loaded,
// whose lists hold their frames' indices until the frames are loaded
extern LS3D_RESULT ImageErrFlg;
extern int LoadImageHandle;
extern const char *ImageFileName;
extern C_list<I3D_target *> LoadTargetList;
// The destructor load4ds.cpp's thunk registers for it: the second $E6 in link order, after the mirror file's (the file
// includes I3D/mesh/I3d_anim_material.h, whose <vector> takes a number)
// SYNTHETIC: LS3DF 0x10060c90
// SYNTHETIC: LS3DF11 0x1005df70
// $E6
LS3D_RESULT LoadImage(const char *file_name, const FILETIME *time);
I3D_mesh_object *LoadMeshImage();
LS3D_RESULT LoadShadowImage(ShadowDef *def, const char *file_name, const FILETIME *time);
// Out of line for LoadShadowImage's vertices, the file's last function; the faces' and parts' are inlined
// TEMPLATE: LS3DF 0x10061790
// ?reserve@?$C_list@UOFFSET_STRUCT@@@@QAEXH@Z

// TEMPLATE: LS3DF11 0x1005d600
// ?reserve@?$C_list@UOFFSET_STRUCT@@@@QAEXH@Z

// Load5ds.cpp (PS2 name): an animation file's data
LS3D_RESULT LoadAnimation5ds(const char *file_name, void **data, const FILETIME *time);
