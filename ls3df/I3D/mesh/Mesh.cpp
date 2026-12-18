// The 3DS loader's mesh helpers: CleanUpVertices, CopyMesh and MatchingNearVertices, and the templates they use
// (XSBTree's, std::vector<bool>'s and std::vector<ushort>'s functions). The original compiled them into this object
// (3.76's Mesh.obj, target/LS3D.dll, has them, only its 3DS loader called them), and the linker dropped them: the PC
// build has no loader, so nothing in the DLL calls them. They are here for what the object asked of the linker: the
// call of memmove makes it take memmove.obj from the C library here, ahead of the exception handler's, and their
// function COMDATs take part in the linker's sort of the folded groups. What is left in the DLL is the engine header's
// statics, at 0x10061990-0x100619b0: the header's zero vector's $E, the vector (0x101c3c24) and the identity matrix
// (0x1009d358). The signatures are 3.76's publics; the types' and helpers' names, XSBTree's members and its size
// are guesses from the code.
#include "I3D/I3D.h"

#include <math.h>
#include <string.h>
#include <vector>

// A point of MatchingNearVertices (a guess: the 3.76 symbols name only XSBTree's argument, MNV_POINT)
struct MNV_POINT {
    float x, y, z;
    ushort index;                       // of the vertex
    bool done;                          // merged into an earlier one
};

// A binary search tree in one block of nodes, as XSBTree.h's, in 3.76's shape (the point is 16 bytes, and the tree
// copies its nodes in order into an array): the key is x, the nodes with equal keys make a ring.
template<class T>
class XSBTree {
public:
    struct _NODE {
        T data;
        _NODE *left, *right;            // the smaller and the larger keys
        _NODE *next;                    // the ring of equal keys
    };

    _NODE *root;                        // the block, the root first
    _NODE *free;                        // the next node of the block
    int size;                           // of the block
    bool ok;                            // the block was allocated
    T tmp;                              // what Add_r adds
    uint unknown_20[6];
    int unknown_38;
    T *dest;                            // what Cpy2List fills

    XSBTree(ushort n)
    {
        ok = true;
        root = (_NODE *)new char[n * sizeof(_NODE)];
        if (!root)
            ok = false;
        size = n;
        free = root;
        unknown_38 = 0;
    }

    ~XSBTree()
    {
        if (root)
            delete root;
    }

    T *Add(const T &t)
    {
        if (free == root) {
            root->data = t;
            root->left = NULL;
            root->right = NULL;
            root->next = free;
            free++;
            return NULL;
        }
        tmp = t;
        return Add_r(root);
    }

    // Copies the nodes in the order of their keys, each key's ring after its first
    void Cpy2List(T *list)
    {
        if (root == free)
            return;
        dest = list;
        if (root->left)
            Cpy2ListSorted_r(root->left);
        *dest++ = root->data;
        for (_NODE *n = root->next; n != root; n = n->next)
            *dest++ = n->data;
        if (root->right)
            Cpy2ListSorted_r(root->right);
    }

protected:
    T *Add_r(_NODE *n);
    void Cpy2ListSorted_r(_NODE *n);
};

// Drops the vertices no face uses (each takes the place of the last one) and copies the vertices and the faces, as
// CopyMesh
// Drops the vertices no face uses (each takes the place of the last one) and copies the vertices and the faces, as
// CopyMesh
void CleanUpVertices(std::vector<S_vector> &verts, std::vector<I3D_triface> &faces, S_vector **out_verts,
                     uint *num_out_verts, ushort **out_faces, uint *num_out_faces)
{
    int i, j;
    std::vector<bool> used(verts.size(), false);
    std::vector<ushort> remap(verts.size());

    for (i = faces.size(); i--;) {
        for (j = 3; j; j--)
            used[faces[i][j - 1]] = true;
    }

    int num = verts.size();
    for (i = 0; i < num; i++) {
        remap[i] = i;
        if (!used[i]) {
            verts[i] = verts[num - 1];
            used[i] = used[num - 1];
            num--;
            remap[num] = i;
            i--;
        }
    }

    *out_verts = (S_vector *)new char[num * sizeof(S_vector)];
    if (!*out_verts)
        return;
    *num_out_verts = num;
    S_vector *dst = *out_verts;
    const S_vector *src = verts.begin();
    uint k;
    for (k = num; k; k--)
        *dst++ = *src++;

    *out_faces = (ushort *)new char[faces.size() * sizeof(I3D_triface)];
    if (!*out_faces)
        return;
    *num_out_faces = faces.size();
    ushort *face = *out_faces;
    const I3D_triface *f = faces.begin();
    for (k = faces.size(); k; k--, f++) {
        for (j = 3; j--;)
            *face++ = remap[(*f)[j]];
    }
}

// Copies the vertices and the faces, each face with its vertices in the opposite order
// Copies the vertices and the faces, each face with its vertices in the opposite order
void CopyMesh(std::vector<S_vector> &verts, std::vector<I3D_triface> &faces, S_vector **out_verts, uint *num_out_verts,
              ushort **out_faces, uint *num_out_faces)
{
    int i;

    uint nv = verts.size();
    *out_verts = (S_vector *)new char[nv * sizeof(S_vector)];
    if (!*out_verts)
        return;
    *num_out_verts = nv;
    S_vector *dst = *out_verts;
    const S_vector *src = verts.begin();
    uint k;
    for (k = nv; k; k--)
        *dst++ = *src++;

    *out_faces = (ushort *)new char[faces.size() * sizeof(I3D_triface)];
    if (!*out_faces)
        return;
    *num_out_faces = faces.size();
    ushort *face = *out_faces;
    uint nf = faces.size();
    const I3D_triface *f = faces.begin();
    for (k = nf; k; k--, f++) {
        for (int j = 3; j; j--)
            *face++ = (*f)[j - 1];
    }
}

// What a vertex is merged into (first) and the vertex's number among the kept ones (second)
struct MNV_MAP {
    ushort first;
    ushort second;
};

// Merges the vertices that are nearer than 0.001 on each axis, in the vertices' order sorted by x, then removes the
// faces left with a repeated vertex. The vertices and the faces are returned in new arrays; the faces are those of
// the call, renumbered
void MatchingNearVertices(ushort num_verts, S_vector *verts, uint num_faces, ushort *faces, ushort *out_num_verts,
                          S_vector **out_verts, uint *out_num_faces, ushort **out_faces)
{
    int i;
    XSBTree<MNV_POINT> tree(num_verts);
    MNV_POINT *points = (MNV_POINT *)new char[num_verts * sizeof(MNV_POINT)];
    MNV_MAP *map = (MNV_MAP *)new char[num_verts * sizeof(MNV_MAP)];

    if (!tree.ok || !map) {
        dbgPrintf(" !! Out of memory !!  MatchingNearVertices() [1]");
    } else {
        MNV_POINT p;
        p.done = false;
        for (i = 0; i < num_verts; i++) {
            p.x = verts[i].x;
            p.y = verts[i].y;
            p.z = verts[i].z;
            p.index = i;
            tree.Add(p);
        }
        tree.Cpy2List(points);

        MNV_MAP *m = map;
        for (uint n = num_verts; n; n--, m++)
            m->first = 0xffff;

        int num_left = num_verts;
        MNV_POINT *end = points + num_verts;
        for (MNV_POINT *a = points; a < end;) {
            MNV_POINT *b;
            for (b = a + 1; b < end; b++) {
                if (!(fabs(b->x - a->x) < 0.001))
                    break;
            }
            for (; a < b; a++) {
                for (MNV_POINT *c = a + 1; c < b; c++) {
                    if (!c->done && fabs(a->x - c->x) < 0.001 && fabs(a->y - c->y) < 0.001 &&
                        fabs(a->z - c->z) < 0.001) {
                        map[points[c - points].index].first = points[a - points].index;
                        c->done = true;
                        num_left--;
                    }
                }
            }
        }

        *out_num_verts = num_left;
        *out_verts = (S_vector *)new char[num_left * sizeof(S_vector)];
        if (!*out_verts) {
            dbgPrintf(" !! Out of memory !!  MatchingNearVertices() [2]");
        } else {
            S_vector *v = *out_verts;
            for (i = 0; i < num_verts; i++) {
                if (map[i].first == 0xffff)
                    *v++ = verts[i];
            }

            int kept = 0;
            for (i = 0; i < num_verts; i++) {
                map[i].second = kept;
                if (map[i].first == 0xffff)
                    kept++;
            }

            if (num_faces && faces) {
                for (uint k = 0; k < num_faces * 3; k++) {
                    MNV_MAP *m = &map[faces[k]];
                    faces[k] = m->first != 0xffff ? map[m->first].second : m->second;
                }
            }

            int f;
            for (f = 0; f < (int)(num_faces * 3); f += 3) {
                if (faces[f] == faces[f + 1] || faces[f + 1] == faces[f + 2] || faces[f] == faces[f + 2]) {
                    uint last = num_faces * 3 - 3;
                    faces[f] = faces[last];
                    faces[f + 1] = faces[last + 1];
                    faces[f + 2] = faces[last + 2];
                    num_faces--;
                    f -= 3;
                }
            }

            *out_faces = (ushort *)new char[num_faces * sizeof(I3D_triface)];
            if (*out_faces) {
                *out_num_faces = num_faces;
                memmove(*out_faces, faces, num_faces * sizeof(I3D_triface));
            } else {
                dbgPrintf(" !! Out of memory !!  MatchingNearVertices() [3]");
            }
        }
    }

    if (points)
        delete points;
    if (map)
        delete map;
}

template<class T>
T *XSBTree<T>::Add_r(_NODE *n)
{
    if (tmp.x == n->data.x) {
        _NODE *p = n;
        while (p->next != n)
            p = p->next;
        p->next = free;
        free->data = tmp;
        free->left = root;
        free->right = NULL;
        free->next = n;
        free++;
        return &n->data;
    }
    if (tmp.x < n->data.x) {
        if (n->left)
            return Add_r(n->left);
        n->left = free;
        free->data = tmp;
        free->left = NULL;
        free->right = NULL;
        free->next = free;
        free++;
        return NULL;
    }
    if (n->right)
        return Add_r(n->right);
    n->right = free;
    free->data = tmp;
    free->left = NULL;
    free->right = NULL;
    free->next = free;
    free++;
    return NULL;
}

template<class T>
void XSBTree<T>::Cpy2ListSorted_r(_NODE *n)
{
    do {
        if (n->left)
            Cpy2ListSorted_r(n->left);
        *dest++ = n->data;
        for (_NODE *r = n->next; r != n; r = r->next)
            *dest++ = r->data;
        n = n->right;
    } while (n);
}
