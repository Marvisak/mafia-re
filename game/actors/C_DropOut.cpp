// The parts that fall off the cars (PS2 C_DropOut.cpp; the PC's file is most likely the one at 0x443a30-0x44442c,
// docs/game-files.md, between C_drop_in_weapon.cpp and C_ff_manager.cpp as PS2's sorts), which starts with the
// constructor. Stubs so far, for C_car's Drop_Out and PlayRecord: the constructor, the destructor, the vtable's
// overrides and InitBox and InitWheel.

#include "actors/C_DropOut.h"

#include "stub.h"

// STUB: GAME 0x443a30
C_DropOut::C_DropOut()
{
    StubLog("C_DropOut::C_DropOut");
}

// STUB: GAME 0x443af0
C_DropOut::~C_DropOut()
{
    StubLog("C_DropOut::~C_DropOut");
}

// STUB: GAME 0x443b30
bool C_DropOut::Init(I3D_frame *frm)
{
    StubLog("C_DropOut::Init");
    return C_PhThing::Init(frm);
}

// STUB: GAME 0x443d10
void C_DropOut::GameInit()
{
    StubLog("C_DropOut::GameInit");
    C_PhThing::GameInit();
}

// STUB: GAME 0x443d30
void C_DropOut::GameDone()
{
    StubLog("C_DropOut::GameDone");
    C_PhThing::GameDone();
}

// STUB: GAME 0x443d80
void C_DropOut::AI(uint time)
{
    StubLog("C_DropOut::AI");
    C_PhThing::AI(time);
}

// STUB: GAME 0x443da0
void C_DropOut::Update(uint time)
{
    StubLog("C_DropOut::Update");
    C_PhThing::Update(time);
}

// STUB: GAME 0x443dc0
void C_DropOut::ChangeState()
{
    StubLog("C_DropOut::ChangeState");
    C_PhThing::ChangeState();
}

// The base's: the original only jumps there
// STUB: GAME 0x443f30
void C_DropOut::InitWheel(S_DROPOUT_WHEEL *wheel)
{
    StubLog("C_DropOut::InitWheel");
    C_PhThing::InitWheel(wheel);
}

// STUB: GAME 0x443f40
void C_DropOut::InitBox(S_DROPOUT_BOX *box)
{
    StubLog("C_DropOut::InitBox");
    kind = box->kind;
    C_PhThing::InitBox((S_THING_BOX *)box);
}

// STUB: GAME 0x443f60
bool C_DropOut::Collision(C_actor *act, const S_vector &v1, const S_vector &v2, const S_vector &v3, float f,
    I3D_frame *frm)
{
    StubLog("C_DropOut::Collision");
    return C_PhThing::Collision(act, v1, v2, v3, f, frm);
}

// STUB: GAME 0x443fa0
bool C_DropOut::Hit(int type, const S_vector &v1, const S_vector &v2, const S_vector &v3, float f, C_actor *act,
    uint u, I3D_frame *frm)
{
    StubLog("C_DropOut::Hit");
    return C_PhThing::Hit(type, v1, v2, v3, f, act, u, frm);
}

// The linker folds it with C_dyn_object::PlayStep, whose STUB marker names the copy here (0x443ff0)
void C_DropOut::PlayStep(int a)
{
    StubLog("C_DropOut::PlayStep");
    C_PhThing::PlayStep(a);
}

// STUB: GAME 0x4442a0
bool C_DropOut::AddToCutscene()
{
    StubLog("C_DropOut::AddToCutscene");
    return C_PhThing::AddToCutscene();
}

// STUB: GAME 0x4442c0
int C_DropOut::RecordKey(int a)
{
    StubLog("C_DropOut::RecordKey");
    return C_PhThing::RecordKey(a);
}

// The linker's folded empty function of the out-of-line kind (0x4ab130)
void C_DropOut::PlayRecord(int a)
{
}
