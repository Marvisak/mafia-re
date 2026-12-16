// The collision volume (PS2 I3d_volume.cpp), at 0x1005a7a0-0x1005aad0 in the original: I3D_volume in PS2's order, the
// destructor after the constructor. The header's zero vector has its $E at the end (0x1005aab0). Names are the PS2
// build's unless noted.
#include "I3D/I3D.h"

// The members before the box are zeroed before the vtable is set: they are initialized, the others assigned
// FUNCTION: LS3DF 0x1005a7a0
// FUNCTION: LS3DF11 0x10057e50
I3D_volume::I3D_volume() :
    volume_type(I3DVOLUME_NULL),
    material_id(0),
    unknown_148(0),
    unknown_14c(0),
    unknown_150(0)
{
    m_Type = FRAME_VOLUME;
    bbox.Invalidate();
    unknown_16c = 0;
    unknown_170 = 0;
}

// FUNCTION: LS3DF 0x1005a840
// FUNCTION: LS3DF11 0x10057ef0
I3D_volume::~I3D_volume()
{
}

// FUNCTION: LS3DF 0x1005a850
// FUNCTION: LS3DF11 0x10057f00
I3D_VOLUMETYPE I3D_volume::GetVolumeType() const
{
    return volume_type;
}

// Makes a dummy named "vol..." a volume's place: its name set, then updated, and the dummy returned as the volume
// (3.76's, which only the 3.76 loader called; the linker drops it from the PC build. The 3.76 symbol is a static
// member taking the dummy and the name)
I3D_volume *I3D_volume::CreateAutoVolume(I3D_dummy *dummy, char *name)
{
    if (strnicmp(name, "vol", 3))
        return NULL;
    dummy->SetName(name);
    dummy->Update();
    return (I3D_volume *)dummy;
}

inline void I3D_volume::SetWMatrixValid()
{
    m_FrmFlags |= FRMFLAGS_WMAT_VALID;
}

// The world matrix is the local one, whatever the parent
inline void I3D_volume::SetWMatrixFromLocal()
{
    m_Matrix = GetLocalMatrix();
    SetWMatrixValid();
}

// A moved volume's scale is made to fit its type, then its world matrix is made from it
// FUNCTION: LS3DF 0x1005a860
// FUNCTION: LS3DF11 0x10057f10
void I3D_volume::UpdateV()
{
    if (m_FrmFlags & FRMFLAGS_UPDATE) {
        switch (volume_type) {
        case I3DVOLUME_MESH:
            SetScale(S_vector(1.0f, 1.0f, 1.0f));
            SetPos(GetWorldPos());
            break;
        case I3DVOLUME_SPHERE:
        case I3DVOLUME_CYLINDER:
            SetScale(S_vector(m_Scale.x, m_Scale.x, m_Scale.x));
            break;
        case I3DVOLUME_RECTANGLE:
            {
                S_vector s = m_Scale;
                s.y = 1.0f;
                SetScale(s);
            }
            break;
        }
    }
    SetWMatrixFromLocal();
}
