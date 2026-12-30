#pragma once

// The 3D engine's classes (PS2 I3d_*.cpp), each in the header of its source file, in the order the game's
// objects show the original's had them (the copies behind C_program::Process, which inlines nothing): the
// frame, the animation set, the meshes, visual, object, camera, lit object, model, scene, sound. The others
// follow in no known order, the material before the landscape by the lit object file's copies (see its comment).
#include "I3D/I3d_common.h"
#include "I3D/frames/I3d_frame.h"
#include "I3D/anim/I3d_animation.h"
#include "I3D/mesh/I3d_mesh.h"
#include "I3D/visuals/I3d_visual.h"
#include "I3D/visuals/I3d_object.h"
#include "I3D/frames/I3d_camera.h"
#include "I3D/visuals/I3d_lit_object.h"
#include "I3D/anim/I3d_pose.h"
#include "I3D/anim/I3d_interpolator.h"
#include "I3D/frames/I3d_model.h"
#include "I3D/frames/I3d_sector.h"
#include "I3D/frames/I3d_portal.h"
#include "I3D/I3d_scene.h"
#include "I3D/frames/I3d_sound.h"
#include "I3D/frames/I3d_dummy.h"
#include "I3D/frames/I3d_light.h"
#include "I3D/frames/I3d_user.h"
#include "I3D/frames/I3d_joint.h"
#include "I3D/frames/I3d_volume.h"
#include "I3D/visuals/I3d_emitor.h"
#include "I3D/frames/I3d_target.h"
#include "I3D/frames/I3d_occluder.h"
#include "I3D/frames/I3d_area.h"
#include "I3D/visuals/I3d_shadow.h"
#include "I3D/visuals/I3d_billboard.h"
#include "I3D/visuals/I3d_singlemesh.h"
#include "I3D/visuals/I3d_morph.h"
#include "I3D/visuals/I3d_singlemorph.h"
#include "I3D/visuals/I3d_particle.h"
#include "I3D/mesh/I3d_material.h"
#include "I3D/visuals/I3d_landscape.h"
#include "I3D/visuals/I3d_mirror.h"
#include "I3D/I3d_driver.h"
#include "I3D/render/render_state.h"
#include "I3D/render/render_lists.h"
#include "I3D/visuals/I3d_shadow_visual.h"
#include "I3D/visuals/I3d_projector.h"
#include "I3D/I3d_internal.h"

#ifdef LS3DF_ENGINE
// The face group's and the visual's accessors the lit object calls, behind every class (I3d_mesh.h, I3d_visual.h)
// FUNCTION: LS3DF 0x1002acd0
// FUNCTION: LS3DF11 0x10029fa0
inline I3D_material *const &I3D_face_group::GetMaterial() const
{
    return material;
}

// FUNCTION: LS3DF 0x1002ace0
// FUNCTION: LS3DF11 0x10029fb0
inline const int &I3D_face_group::GetNumFaces() const
{
    return num_faces;
}

// FUNCTION: LS3DF 0x1002acf0
// FUNCTION: LS3DF11 0x10029fc0
inline I3D_face_group *const &I3D_face_group::GetNextFGroup() const
{
    return next;
}

// FUNCTION: LS3DF 0x1002ad00
// FUNCTION: LS3DF11 0x10029fd0
inline const S_matrix &I3D_visual::GetGeoMatrix()
{
    if (vis_flags & VISF_WORLD_SPACE)
        return IdentityMatrix;
    return GetMatrix();
}
#endif

// The game's copy of the face group's material accessor (in the class in the game's view, I3d_mesh.h)
// LIBRARY: GAME 0x47ad40
// ?GetMaterial@I3D_face_group@@QBEABQAVI3D_material@@XZ
