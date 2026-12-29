// The broken glass (PS2 VE_BreakageGlass.cpp; the PC's file is the one at 0x5605c0-0x56488c, after tshift.cpp as on
// PS2, docs/game-files.md), in PS2's order: the panes made single objects again, the pool, the pieces' tick, and the
// breaking (BreakGlass cuts the mesh into pieces and makes each an object); the mesh vectors' out-of-line templates
// last (annotated by name in VE_BreakageGlass.h).

#define GAME_S_VECTOR_MAGNITUDE_STEPWISE
#include "vehicles/VE_BreakageGlass.h"

#include "actors/C_actor.h"
#include "collision/g_colls.h"
#include "mission/Mission.h"
#include "mission/game.h"

#include "I3D/I3D.h"

// The moving objects the pieces' lines down leave out: every one with a flag of the low 16 bits (DYNCOLLF_*; the name
// is ours)
#define SHARD_COLL_FLAGS 0xffff

// The game's S_vector and S_plane functions (I3d_math.h declares them for the game only), defined here: in I3d_math.h
// they would move the /YX deferred items of seven game files.

// The distance from the plane through p with the normal n (Insanity3D's)
inline float S_vector::DistanceToPlane(const S_vector &p, const S_vector &n) const
{
    return Dot(n) - p.Dot(n);
}

// Insanity3D's Intersection with its IntersectionPosition written in, f taking the position along the line (Tick keeps
// both in one slot)
inline bool S_plane::Intersection(const S_vector &pos, const S_vector &dir, S_vector &ret) const
{
    float f = normal.Dot(dir);
    if (fabs(f) < MRG_ZERO)
        return false;
    f = -(normal.Dot(pos) + d) / f;
    ret = pos + dir * f;
    return true;
}

// Makes a pane whose pieces are all out a single object again: one object per parent frame of the pieces, at the
// middle of their positions, whose mesh has the pieces' triangles in the object's space. The pieces are released.
// FUNCTION: GAME 0x5605c0
bool PrepareGlassSingleObject(S_DICE &dice)
{
    std::vector<I3D_frame *> parents;
    for (int i = dice.num_objs; i--;)
    {
        if (parents.size())
        {
            int k;
            for (k = parents.begin() == NULL ? 0 : parents.end() - parents.begin(); k--;)
            {
                if (dice.objs[i].frame->GetParent() == parents[k])
                    break;
            }
            if (k < 0)
                parents.push_back(dice.objs[i].frame->GetParent());
        }
        else
            parents.push_back(dice.objs[i].frame->GetParent());
    }
    I3D_material *mat = ((I3D_object *)dice.objs[0].frame)->GetMesh()->GetLOD(0)->fgroups->material;
    for (int p = parents.begin() == NULL ? 0 : parents.end() - parents.begin(); p--;)
    {
        I3D_frame *obj = driver->CreateVisual(I3D_VISUAL_OBJECT);
        if (!obj)
            return false;
        obj->LinkTo(parents[p], 0);
        S_vector center(0.0f, 0.0f, 0.0f);
        int count = 0;
        for (int q = dice.num_objs; q--;)
        {
            if (dice.objs[q].frame->GetParent() == parents[p])
            {
                center += dice.objs[q].frame->GetPos();
                count++;
            }
        }
        center /= count;
        obj->SetPos(center);
        obj->SetDir(S_vector(0.0f, 1.0f, 0.0f), 0.0f);
        obj->Update();
        act_mission->GetScene()->SetFrameSector(obj);
        I3D_face_group *fg = driver->CreateFaceGroup();
        fg->SetMaterial(mat);
        I3D_triface *faces = fg->CreateFaces(count);
        if (!faces)
            return false;
        for (int f = 0; f < count; f++)
        {
            faces[f].vi[0] = f * 3 + 2;
            faces[f].vi[1] = f * 3 + 1;
            faces[f].vi[2] = f * 3;
        }
        I3D_vertex *verts = new I3D_vertex[count * 3];
        if (!verts)
            return false;
        int n;
        I3D_vertex *v = verts;
        for (n = 0; n < dice.num_objs; n++)
        {
            if (dice.objs[n].frame->GetParent() == parents[p])
            {
                I3D_vertex *src = ((I3D_object *)dice.objs[n].frame)->GetMesh()->GetLOD(0)->LockVertices(0);
                v[0] = src[0];
                v[1] = src[1];
                v[2] = src[2];
                ((I3D_object *)dice.objs[n].frame)->GetMesh()->GetLOD(0)->UnlockVertices();
                v += 3;
            }
        }
        v = verts;
        for (n = 0; n < dice.num_objs; n++)
        {
            if (dice.objs[n].frame->GetParent() == parents[p])
            {
                S_matrix m = dice.objs[n].frame->GetMatrix();
                v[0].pos *= m;
                v[1].pos *= m;
                v[2].pos *= m;
                v[0].normal.RotateByMatrix(m);
                v[1].normal.RotateByMatrix(m);
                v[2].normal.RotateByMatrix(m);
                m = obj->GetMatrix();
                m.Invert();
                v[0].pos *= m;
                v[1].pos *= m;
                v[2].pos *= m;
                v[0].normal.RotateByMatrix(m);
                v[1].normal.RotateByMatrix(m);
                v[2].normal.RotateByMatrix(m);
                v += 3;
            }
        }
        I3D_mesh_level *level = driver->CreateMeshLevel();
        if (!level)
        {
            delete[] verts;
            return false;
        }
        level->SetVertexMesh(verts, count * 3);
        delete[] verts;
        level->AddFGroup(fg, false);
        level->mesh_flags &= ~MESHF_ENVMAP;
        level->UpdateBBox();
        I3D_mesh_object *mesh = driver->CreateMesh();
        if (!mesh)
        {
            level->Release();
            return false;
        }
        mesh->SetLOD(level, 0);
        level->Release();
        mesh->UpdateBoundVolume();
        ((I3D_object *)obj)->SetMesh(mesh, false);
        mesh->Release();
        ((I3D_object *)obj)->UpdateVertices(0);
        obj->Update();
        dice.frames.insert(dice.frames.end(), obj);
    }
    for (int j = 0; j < dice.num_objs; j++)
    {
        dice.objs[j].frame->LinkTo(NULL, 0);
        dice.objs[j].frame->Release();
        dice.objs[j].frame = NULL;
    }
    return true;
}

// PrepareGlassSingleObject's original tail: its `ret` at 0x560da9 ends at 0x560daa, then 0x560daa-0x560daf
// are six 0x90 aligner fill bytes before the next original row 0x560db0. No branch in 0x5605c0-0x560da9
// targets at or past 0x560daa (49 unique targets, max 0x560d91) and no dword in the body points into the
// fill, while our compiled body is 0x7ee bytes against the true 0x7ea, so reccmp's min(orig_max, recomp)
// window had been carrying four of the fill bytes as unmatched nops. The donor de7efb780 C_railway.cpp
// cycle 1068 records this address, inert there on its older body. Boundary annotation only, no statement,
// call, field, type or codegen change.
// GLOBAL: GAME 0x560daa
// PrepareGlassSingleObject_unknown_560daa

// The gravity goes through a temporary, as PS2's
// FUNCTION: GAME 0x560db0
bool C_Break_plain_glass::Init(int num)
{
    gravity = S_vector(0.0f, -8.0f, 0.0f);
    pool_size = num;
    pool_last = num;
    pool = new S_DICE[num];
    if (!pool)
        return false;
    memset(pool, 0, pool_size * sizeof(S_DICE));
    dices.clear();
    return true;
}

// The pool's panes and the broken ones alike, from the last one, as PS2's: the frames unlinked and released, the pieces
// released and freed. The broken ones go through begin()[i]: dices[i] adds the index's offset to the array the other
// way round.
// FUNCTION: GAME 0x560f40
bool C_Break_plain_glass::Done()
{
    if (pool)
    {
        for (int i = pool_size; i--;)
        {
            if (pool[i].frames.size())
            {
                for (int j = pool[i].frames.size(); j--;)
                {
                    pool[i].frames[j]->LinkTo(NULL, 0);
                    pool[i].frames[j]->Release();
                }
                if (pool[i].objs)
                    delete[] pool[i].objs;
            }
            else if (pool[i].objs)
            {
                for (int j = pool[i].num_objs; j--;)
                {
                    if (pool[i].objs[j].frame)
                        pool[i].objs[j].frame->Release();
                }
                delete[] pool[i].objs;
            }
        }
        delete[] pool;
    }
    int i;
    for (i = dices.size(); i--;)
    {
        if (dices.begin()[i].frames.size())
        {
            for (int j = dices.begin()[i].frames.size(); j--;)
            {
                dices.begin()[i].frames[j]->LinkTo(NULL, 0);
                dices.begin()[i].frames[j]->Release();
            }
            if (dices.begin()[i].objs)
                delete[] dices.begin()[i].objs;
        }
        else if (dices.begin()[i].objs)
        {
            for (int j = dices.begin()[i].num_objs; j--;)
            {
                if (dices.begin()[i].objs[j].frame)
                    dices.begin()[i].objs[j].frame->Release();
            }
            delete[] dices.begin()[i].objs;
        }
    }
    dices.clear();
    for (i = frames.size(); i--;)
    {
        frames[i]->SetOn(true);
        frames[i]->Release();
    }
    frames.clear();
    return true;
}

// The broken panes' pieces, by the time passed, clamped to 1-83 ms (as the debris'): a falling piece falls under the
// gravity, finds the ground below it once (a line down to TestLineV, its point raised 5 cm), bounces off it when it
// passes it (put back above the plane, its speed cut to 0.4 and its direction scattered around the normal; below 2 m/s
// it stops falling) and turns by its roll; a piece that stopped is laid on the ground along the normal and goes out.
// A pane whose pieces are all out is made a single object again (PrepareGlassSingleObject) and goes into the pool in
// place of the oldest one there, which is released, the last pane taking its place in dices. The PS2 build also fades
// the pieces out and has the distance to the ground as a constant 1.0f, so its pieces never bounce.
// The distance is Insanity3D's S_vector::DistanceToPlane: written out, or through a free helper, the bounce's sums load
// their terms in the other order. speed is initialized before the test, as in PS2. Open: the original inlines one
// size() more in the last pane's assignment, and the erase of the last pane inlines S_DICE's destructor.
// FUNCTION: GAME 0x5611b0
void C_Break_plain_glass::Tick(uint time)
{
    if (time < 1)
        time = 1;
    else if (time > 83)
        time = 83;
    float t = time * .001f;
    // Spell out the VC6 size check so the pane copy below also inlines its frame count.
    for (int i = dices.begin() == NULL ? 0 : dices.end() - dices.begin(); i--;)
    {
        S_DICE &dice = dices[i];
        int dead = 0;
        for (int j = dice.num_objs; j--;)
        {
            if (dice.objs[j].active)
            {
                if (dice.objs[j].falling)
                {
                    dice.objs[j].velocity += gravity * t;
                    if (dice.objs[j].velocity.y < -50.0f)
                    {
                        dice.objs[j].active = false;
                        continue;
                    }
                    S_vector move = dice.objs[j].velocity * t;
                    S_vector pos = dice.objs[j].frame->GetPos();
                    if (!dice.objs[j].ground_tested && dice.objs[j].velocity.y < 0.0f)
                    {
                        dice.objs[j].ground = pos + S_vector(0.0f, -10000.0f, 0.0f);
                        dice.objs[j].ground_normal = S_vector(0.0f, 1.0f, 0.0f);
                        gifCollision.TestLineV(pos, S_vector(0.0f, -500.0f, 0.0f), &dice.objs[j].ground,
                            &dice.objs[j].ground_normal, SHARD_COLL_FLAGS, 0);
                        dice.objs[j].ground.y += .05f;
                        dice.objs[j].ground_tested = true;
                    }
                    pos += move;
                    float dist = pos.DistanceToPlane(dice.objs[j].ground, dice.objs[j].ground_normal);
                    float speed = 0.0f;
                    if (dist < 0.0f)
                    {
                        speed = dice.objs[j].velocity.Magnitude();
                        S_plane pl;
                        pl.normal = dice.objs[j].ground_normal;
                        pl.d = -dice.objs[j].ground.Dot(pl.normal);
                        S_vector from = pos + pl.normal * (dist * -2.0f);
                        S_vector dir = pl.normal * (dist * 3.0f);
                        pl.Intersection(from, dir, pos);
                        pos += pl.normal * .02f;
                        if (speed < 2.0f)
                        {
                            dice.objs[j].frame->SetPos(pos);
                            dice.objs[j].falling = false;
                            continue;
                        }
                        speed *= .4f;
                        // The normal turned two ways, each by a random -1 to 1, member by member: the vectors'
                        // constructor copies its x and y through the FPU, which the original doesn't
                        S_vector vel = dice.objs[j].ground_normal;
                        S_vector a, b;
                        a.x = vel.x;
                        a.y = vel.z;
                        a.z = -vel.y;
                        b.x = vel.z;
                        b.y = vel.y;
                        b.z = -vel.x;
                        a *= (rand() % 200 - 100.0f) * .01f;
                        b *= (rand() % 200 - 100.0f) * .01f;
                        vel += a + b;
                        vel.Normalize();
                        vel *= speed;
                        dice.objs[j].velocity = vel;
                        dice.objs[j].ground_tested = false;
                    }
                    dice.objs[j].roll += t * dice.objs[j].roll_speed;
                    dice.objs[j].frame->SetDir(dice.objs[j].frame->GetDir(), dice.objs[j].roll);
                    dice.objs[j].frame->SetPos(pos);
                    act_mission->GetScene()->SetFrameSector(dice.objs[j].frame);
                    dice.objs[j].frame->Update();
                }
                else
                {
                    dice.objs[j].ground = dice.objs[j].frame->GetPos() + S_vector(0.0f, -10000.0f, 0.0f);
                    gifCollision.TestLineV(dice.objs[j].frame->GetPos() + S_vector(0.0f, .1f, 0.0f),
                        S_vector(0.0f, -500.0f, 0.0f), &dice.objs[j].ground, &dice.objs[j].ground_normal,
                            SHARD_COLL_FLAGS,
                        0);
                    dice.objs[j].frame->SetPos(dice.objs[j].ground + S_vector(0.0f, .05f, 0.0f));
                    act_mission->GetScene()->SetFrameSector(dice.objs[j].frame);
                    dice.objs[j].frame->SetDir(dice.objs[j].ground_normal, 0.0f);
                    dice.objs[j].frame->Update();
                    dice.objs[j].active = false;
                }
            }
            else
                dead++;
        }
        // The pool's pane released as Done releases it, indexed again at each use
        if (dead == dice.num_objs)
        {
            PrepareGlassSingleObject(dice);
            if (++pool_last >= pool_size)
                pool_last = 0;
            if (pool[pool_last].frames.size())
            {
                int k = pool[pool_last].frames.size();
                while (k--)
                {
                    pool[pool_last].frames[k]->LinkTo(NULL, 0);
                    pool[pool_last].frames[k]->Release();
                }
                if (pool[pool_last].objs)
                    delete[] pool[pool_last].objs;
            }
            else if (pool[pool_last].objs)
            {
                for (int k = pool[pool_last].num_objs; k--;)
                {
                    if (pool[pool_last].objs[k].frame)
                        pool[pool_last].objs[k].frame->Release();
                }
                delete[] pool[pool_last].objs;
            }
            pool[pool_last] = dice;
            dices[i] = dices.back();
            dices.pop_back();
        }
    }
}

// FUNCTION: GAME 0x562170
void C_Break_plain_glass::BreakGlass(I3D_frame *frm, const S_vector *dir, const char *sound, bool keep_frame)
{
    S_DICE dice;
    // Keep the two type checks and the final return separate. VC6 accounts for
    // each exit when it places dice in the stack frame, before merging the cleanup.
    if (frm->GetType() != FRAME_VISUAL)
        return;
    else if (((I3D_visual *)frm)->GetVisualType() != I3D_VISUAL_OBJECT)
        return;
    else
    {
        if (keep_frame)
        {
            frames.push_back(frm);
            frm->m_RefCount++;
        }
        frm->SetOn(false);
        memset(&dice, 0, sizeof(dice));
        S_matrix m = frm->GetMatrix();
        S_vector pos = m(3);
        S_vector ground = pos - S_vector(0.0f, -10000.0f, 0.0f);
        S_vector normal(0.0f, 1.0f, 0.0f);
        gifCollision.TestLineV(pos, S_vector(0.0f, -500.0f, 0.0f), &ground, &normal, SHARD_COLL_FLAGS, 0);
        ground.y += .05f;
        std::vector<I3D_vertex> verts;
        std::vector<I3D_triface> faces;
        I3D_material *mat = driver->CreateMaterial();
        if (!CutMesh(frm, &faces, &verts, mat, m))
        {
            mat->Release();
            return;
        }
        dice.num_objs = faces.size();
        dice.objs = new S_DICE_OBJ[dice.num_objs];
        if (!dice.objs)
            return;
        for (int i = dice.num_objs; i--;)
        {
            I3D_visual *vis = driver->CreateVisual(I3D_VISUAL_OBJECT);
            if (!vis)
                return;
            vis->LinkTo(act_mission->GetScene()->GetPrimarySector(), 0);
            vis->Update();
            if (!PrepareObject(i, &faces, &verts, mat, (I3D_object *)vis))
                return;
            dice.objs[i].frame = vis;
            dice.objs[i].velocity.Zero();
            if (dir)
            {
                // Copy the impact direction before drawing the random scale. VC6 then keeps the scale on the x87 stack.
                S_vector velocity = *dir;
                float scale = (rand() % 100 - 20) * .01f;
                dice.objs[i].velocity = velocity * scale;
            }
            dice.objs[i].roll = 0.0f;
            dice.objs[i].roll_speed = (rand() % 120 + 20) * .1f;
            dice.objs[i].active = true;
            dice.objs[i].falling = true;
            dice.objs[i].ground_tested = true;
            dice.objs[i].ground_normal = normal;
            dice.objs[i].ground = ground;
            C_actor::DebustizeFrame(vis);
            vis->SetOn(true);
            act_mission->GetScene()->SetFrameSector(vis);
            vis->Update();
        }
        mat->Release();
        dices.push_back(dice);
        act_mission->GetGame()->Play3DSound(NULL, sound, I3DSOUND_POINT, frm->GetWorldPos(), 1.0f, 25.0f, 1.0f, false,
            .001f, false);
        return;
    }
}

// The frame's mesh cut into pieces: the faces turned towards the first one, copied into faces and verts (three vertices
// each) and moved by m, then every face whose three sides add up to more than 0.7 split at a random point of its longest
// side, until nothing is cut or there are 200 faces. The cut's faces and vertices go in with insert(end(), x), not
// push_back: the original's template copies come out that way. The pair of new faces is declared with the function's locals (in
// the loop the frame is 8 bytes larger). The normals' rotation is lost here: RotateByMatrix's result isn't assigned
// (PS2's is).
// FUNCTION: GAME 0x562780
bool C_Break_plain_glass::CutMesh(I3D_frame *frm, std::vector<I3D_triface> *faces, std::vector<I3D_vertex> *verts,
    I3D_material *mat, S_matrix &m)
{
    std::vector<uint> list;
    I3D_triface halves[2];
    I3D_mesh_level *lod = ((I3D_object *)frm)->GetMesh()->GetLOD(0);
    I3D_vertex *vertices = lod->LockVertices(0);
    I3D_face_group *fg = lod->GetFGroup(0);
    mat->Duplicate(fg->GetMaterial());
    S_vector normal = vertices[fg->GetFaces()[0].vi[0]].normal;
    uint i;
    for (i = 0; i < fg->GetNumFaces(); i++)
    {
        if (vertices[fg->GetFaces()[i].vi[0]].normal.Dot(normal) > 0.0f)
            list.push_back(i);
    }
    for (i = 0; i < list.size(); i++)
    {
        I3D_triface f;
        f.vi[0] = i * 3;
        f.vi[1] = i * 3 + 1;
        f.vi[2] = i * 3 + 2;
        faces->push_back(f);
        verts->push_back(vertices[fg->GetFaces()[list[i]].vi[0]]);
        verts->push_back(vertices[fg->GetFaces()[list[i]].vi[1]]);
        verts->push_back(vertices[fg->GetFaces()[list[i]].vi[2]]);
    }
    for (i = verts->size(); i--;)
    {
        (*verts)[i].pos *= m;
        (*verts)[i].normal.RotateByMatrix(m);
    }
    // Round each summed normal into the new vertex before normalizing it.
    I3D_vertex nv;
    bool cut;
    do
    {
        cut = false;
        for (i = faces->size(); i--;)
        {
            if (faces->size() > 200)
                break;
            I3D_triface &face = (*faces)[i];
            S_vector a = (*verts)[face.vi[0]].pos;
            S_vector b = (*verts)[face.vi[1]].pos;
            S_vector c = (*verts)[face.vi[2]].pos;
            float l1 = (a - b).Magnitude();
            float l2 = (b - c).Magnitude();
            // The closing edge adds X and Z first at 0x562c0c. This affects the .7f cutoff.
            float l3 = (c - a).MagnitudeStepwiseXZY();
            if (l2 + l3 + l1 > .7f)
            {
                int longest = 2;
                if (l1 > l2)
                {
                    if (l1 > l3)
                        longest = 0;
                }
                else if (l2 > l3)
                    longest = 1;
                float t = (rand() % 100) * .01f;
                t = t * .5f + .25f;
                switch (longest)
                {
                case 0:
                    nv.pos = a + (b - a) * t;
                    nv.normal = (*verts)[face.vi[0]].normal + (*verts)[face.vi[1]].normal;
                    nv.normal.Normalize();
                    nv.tex.u = ((*verts)[face.vi[1]].tex.u - (*verts)[face.vi[0]].tex.u) * t + (*verts)[face.vi[0]].tex.u;
                    nv.tex.v = ((*verts)[face.vi[1]].tex.v - (*verts)[face.vi[0]].tex.v) * t + (*verts)[face.vi[0]].tex.v;
                    halves[0].vi[0] = face.vi[0];
                    halves[0].vi[1] = (ushort)verts->size();
                    halves[0].vi[2] = face.vi[2];
                    halves[1].vi[0] = (ushort)verts->size();
                    halves[1].vi[1] = face.vi[1];
                    halves[1].vi[2] = face.vi[2];
                    faces->insert(faces->end(), halves[0]);
                    (*faces)[i] = halves[1];
                    break;
                case 1:
                    nv.pos = b + (c - b) * t;
                    {
                        const I3D_vertex &first = (*verts)[face.vi[1]];
                        const I3D_vertex &second = (*verts)[face[2]];
                        nv.normal = first.normal + second.normal;
                        nv.normal.Normalize();
                    }
                    nv.tex.u = ((*verts)[face.vi[2]].tex.u - (*verts)[face.vi[1]].tex.u) * t + (*verts)[face.vi[1]].tex.u;
                    nv.tex.v = ((*verts)[face.vi[2]].tex.v - (*verts)[face.vi[1]].tex.v) * t + (*verts)[face.vi[1]].tex.v;
                    halves[0].vi[0] = face.vi[0];
                    halves[0].vi[1] = face.vi[1];
                    halves[0].vi[2] = (ushort)verts->size();
                    halves[1].vi[0] = (ushort)verts->size();
                    halves[1].vi[1] = face.vi[2];
                    halves[1].vi[2] = face.vi[0];
                    faces->insert(faces->end(), halves[0]);
                    (*faces)[i] = halves[1];
                    break;
                case 2:
                    nv.pos = c + (a - c) * t;
                    {
                        const I3D_vertex &first = (*verts)[face.vi[2]];
                        const I3D_vertex &second = (*verts)[face[0]];
                        nv.normal = first.normal + second.normal;
                        nv.normal.Normalize();
                    }
                    nv.tex.u = ((*verts)[face.vi[0]].tex.u - (*verts)[face.vi[2]].tex.u) * t + (*verts)[face.vi[2]].tex.u;
                    nv.tex.v = ((*verts)[face.vi[0]].tex.v - (*verts)[face.vi[2]].tex.v) * t + (*verts)[face.vi[2]].tex.v;
                    halves[0].vi[0] = face.vi[0];
                    halves[0].vi[1] = face.vi[1];
                    halves[0].vi[2] = (ushort)verts->size();
                    halves[1].vi[0] = face.vi[1];
                    halves[1].vi[1] = face.vi[2];
                    halves[1].vi[2] = (ushort)verts->size();
                    faces->insert(faces->end(), halves[0]);
                    (*faces)[i] = halves[1];
                    break;
                }
                verts->insert(verts->end(), nv);
                cut = true;
            }
        }
    } while (faces->size() <= 200 && cut);
    lod->UnlockVertices();
    return true;
}

// FUNCTION: GAME 0x563610
bool C_Break_plain_glass::PrepareObject(int num, std::vector<I3D_triface> *faces, std::vector<I3D_vertex> *verts,
    I3D_material *mat, I3D_object *obj)
{
    I3D_face_group *fg = driver->CreateFaceGroup();
    fg->SetMaterial(mat);
    I3D_triface *tf = fg->CreateFaces(2);
    if (!tf)
        return false;
    tf[0].vi[0] = 0;
    tf[0].vi[1] = 1;
    tf[0].vi[2] = 2;
    tf[1].vi[0] = 3;
    tf[1].vi[1] = 4;
    tf[1].vi[2] = 5;
    I3D_vertex *v = new I3D_vertex[6];
    if (!v)
        return false;
    v[0] = (*verts)[(*faces)[num].vi[0]];
    v[1] = (*verts)[(*faces)[num].vi[1]];
    v[2] = (*verts)[(*faces)[num].vi[2]];
    // The donor's arithmetic: the original sums b+a+c and multiplies by 1/3 rather than dividing the a+b+c sum.
    S_vector center = v[1].pos + v[0].pos + v[2].pos;
    center *= 1.0f / 3.0f;
    S_vector normal = (v[0].pos - v[1].pos).Cross(v[2].pos - v[1].pos);
    normal.Normalize();
    obj->SetPos(center);
    obj->SetDir(normal, 0.0f);
    S_matrix inv = obj->GetMatrix();
    S_matrix inv_src = inv;
    inv.Inverse(inv_src);
    v[0].pos *= inv;
    v[1].pos *= inv;
    v[2].pos *= inv;
    v[0].normal.RotateByMatrix(inv);
    v[1].normal.RotateByMatrix(inv);
    v[2].normal.RotateByMatrix(inv);
    v[3] = v[0];
    v[3].normal *= -1.0f;
    v[4] = v[2];
    v[4].normal *= -1.0f;
    v[5] = v[1];
    v[5].normal *= -1.0f;
    I3D_mesh_level *level = driver->CreateMeshLevel();
    if (!level)
    {
        operator delete(v);
        return false;
    }
    level->SetVertexMesh(v, 6);
    operator delete(v);
    level->AddFGroup(fg, false);
    level->mesh_flags &= ~MESHF_ENVMAP;
    level->UpdateBBox();
    I3D_mesh_object *mesh = driver->CreateMesh();
    if (!mesh)
        return false;
    mesh->SetLOD(level, 0);
    level->Release();
    mesh->UpdateBoundVolume();
    obj->SetMesh(mesh, false);
    mesh->Release();
    obj->UpdateVertices(0);
    return true;
}

// The file's initializers by their compiler names, which reccmp pairs only by name: the original's
// .CRT$XCU entries and what they call, in the table's order (tools/enames.py keeps the names current)
// SYNTHETIC: GAME 0x564860
// $E28

// SYNTHETIC: GAME 0x564880
// $E27
