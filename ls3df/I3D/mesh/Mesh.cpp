// A file of which only the engine header's statics are left, at 0x10061990-0x100619b0 in the original: the header's
// zero vector's $E, the vector (0x101c3c24) and the identity matrix (0x1009d358). Nothing else of it is in the DLL, not
// even a string, so its functions were dropped by /OPT:REF or compiled out on PC (docs/ls3df-files.md). The name is
// the 3.76 engine's object's there (Mesh.obj, target/LS3D.dll), whose functions only its 3DS loader called
// (CleanUpVertices, CopyMesh, MatchingNearVertices): with Load3ds.cpp compiled out, the linker dropped them.
#include "I3D/I3D.h"
