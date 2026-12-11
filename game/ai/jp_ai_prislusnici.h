#pragma once

#include "Main.h"
#include "I3D/I3d_math.h"

#include <vector>

class C_actor;
class C_car;
class C_entity;
class C_human;
class I3D_frame;

// The police (PS2 jp_ai_prislusnici.cpp, "prislusnici" the police officers, most likely the PC's file at
// 0x538c80-0x53e4ac). The classes' and the structs' names are PS2's, the members' are ours: those whose meaning isn't
// known are named by their offset.

// A frame the police show for an action (PS2 ai_anim_item), 0x10 bytes
struct ai_anim_item
{
    int unknown_0;                      // 0x0, nothing but Clear touches the items (no PC code adds one)
    int unknown_4;                      // 0x4
    int unknown_8;                      // 0x8
    I3D_frame *frame;                // 0xc, unlinked, turned off and released by Clear
};

// The police's frames (PS2 ai_animitem_manager), the notice board's base: PS2 calls its methods on the board itself
class ai_animitem_manager
{
private:
    std::vector<ai_anim_item> items;    // 0x0

public:
    // PS2 names
    void Clear();
    void Init();
};

// ai_police_action::flags' bits (the names are ours)
#define POLICEACT_F_KICKING 0x1         // a member has the AIACTION_KICKDRIVER action (Tick's head)
#define POLICEACT_F_RESTART 0x2         // TakZnovuDoToho's: Tick starts the action over
#define POLICEACT_F_NO_CAR 0x4          // ZbavSeAutaSmrdi's: the car is given up; Event's POLICE_LEAVE tests it
#define POLICEACT_F_ODD_SEAT_DOWN 0x8   // AI: an odd seat taken, the officer takes seat - 1 (and keeps to it while set)
#define POLICEACT_F_EVEN_SEAT_UP 0x10   // an even seat taken, seat + 1
#define POLICEACT_F_CHECK_ODD_SEAT 0x20     // Tick sets it every 3 s: AI then tests the odd seat again and clears it
#define POLICEACT_F_CHECK_EVEN_SEAT 0x40    // the same for an even seat

// ai_police_action::state (the names are guesses, after what leads to each): kill (MamProVasAkciHosi's mode 0,
// PlukovnikuRadsiHoSejmem...), fine (2) and arrest (4, PlukovnikuRadsiHoZatknem...), each by car and on foot, and
// MamProVasAkciHosi's mode is the first of its pair; the barricade fight (6) and the ended action (7) stand alone
#define POLICEACT_KILL_CAR 0
#define POLICEACT_KILL_FOOT 1
#define POLICEACT_FINE_CAR 2
#define POLICEACT_FINE_FOOT 3
#define POLICEACT_ARREST_CAR 4
#define POLICEACT_ARREST_FOOT 5
#define POLICEACT_BARRICADE 6
#define POLICEACT_ENDED 7

// ai_police_action::substate: the officers have the car or are on foot
#define POLICEACT_SUB_CAR 0
#define POLICEACT_SUB_FOOT 1

// An action the police carry out (PS2 ai_police_action) against a suspect, 0x6c bytes (PS2's 0x80, its members after
// the vector 4 bytes further on than the PC's). Its destructor's copy the linker kept is AIManager's file's (0x538c30,
// folded with the fighting parties'). The members' names are ours.
struct ai_police_action
{
    // 0x0, 0xc, the suspect's last known position and direction, which PanoveKokotPremistujePrdel records as he gets
    // in or out of a car (MamProVasAkciHosi starts them at the origin, looking along x), and the car hunt starts from
    S_vector last_pos;
    S_vector last_dir;
    // 0x18 (PS2 0x20), the officers: PS2's CoVlastneRobimPlukovniku finds the action an actor is in (the PC's 0x53bb60
    // the same), KolikatejSemSefe the actor's place in them
    std::vector<C_actor *> members;
    uint last_pos_time;                 // 0x28, the game time of last_pos, 0 for none
    int state;                          // 0x2c, POLICEACT_*: PS2's Tick switches on it, ZbavSeAutaSmrdi moves it on
    int id;                             // 0x30, the action's number (JaChcuCislo's), which MamCisloDejAkci finds
    // 0x34, 0 while the officers have the car, 1 once they are on foot (the states go in such pairs: 0 and 1, 2 and 3,
    // 4 and 5); HosiKoncime keeps the state in it while the action is ended (7), TakZnovuDoToho restores it from there
    int substate;
    // 0x38, rnd(15 s) + 60 s from the start: past it a KILL_CAR action has S_shvestky::SerSeMuDoCesty called (the name
    // is a guess)
    uint block_way_time;
    int start_time;                    // 0x3c, the game time MamProVasAkciHosi created the action
    // 0x40, 0x44, the game time an officer last saw the suspect, and for how long they have seen him
    // (PanoveCekamVasNaWCSesynchronizujemSiCas's; a new state starts both over)
    uint last_seen;
    uint seen_time;
    uint next_call_time;                // 0x48, when an officer may next look for a telephone to call the police
    uint unusable_time;                 // 0x4c, for how long the action's car has been unusable
    int flags;                          // 0x50, bits PS2's Tick and ZbavSeAutaSmrdi set and test
    int seat_reset_time;                // 0x54, when Tick next resets the seat flags (each 3 s)
    int unknown_58;                     // 0x58, MamProVasAkciHosi clears it; nothing reads it
    // 0x5c, the action's car, which the shift's end stops (0x53d7b0, PS2's ZastavMotorizovaneJednotky, which puts
    // away the members in it) and PS2's ZbavSeAutaSmrdi ("get rid of the car, stinker") clears
    C_car *car;
    C_human *suspect;                   // 0x60, the human the action is about
    C_car *suspect_car;                 // 0x64, the car he was last seen in, -1 while he hasn't been seen
    bool on_foot;                       // 0x68, he was last seen without a car

    // PS2 names (the parameters' names are ours): the action ended ("lads, we're finishing"; 0x538c80), an event
    // to every officer (0x538da0)
    void HosiKoncime(C_actor *actor, bool except_actor);
    void EventVsem(C_actor *actor, uint event, void *data);
    // The action by the time passed, which the board's Tick calls (PS2 name)
    void Tick(uint time);
    // PS2 names (the parameters' names are ours): the officer's place in the action ("which boss am I"; 0x53b240), back
    // to the start ("so, into it again"; 0x53b750: the members free again), and the car given up ("get rid of the car,
    // stinker"; 0x53b9a0). PS2's ProhodteSiHodnosti has no PC function
    uint KolikatejSemSefe(C_actor *actor);
    // "Gentlemen, I'm waiting for you in the loo, let's synchronize our watches" (PS2 name; 0x53b270, Tick's)
    void PanoveCekamVasNaWCSesynchronizujemSiCas(uint time);
    void TakZnovuDoToho();
    // quiet: true keeps an ended action from sending ENTITY_EVENT_POLICE_GET_OUT (the name is a guess)
    void ZbavSeAutaSmrdi(bool quiet);
};

// The police's notice board (PS2 ai_police_nastenka, "nastenka" Czech for a notice board), a member of AIManager, 0x34
// bytes (PS2's 0x2c). Its methods' names are PS2's, Czech.
class ai_police_nastenka : public ai_animitem_manager
{
    friend class C_program;
    friend class ai_police_action;
private:
    std::vector<ai_police_action> actions;  // 0x10 (PS2 0xc)
    // 0x20, the next action's number (JaChcuCislo, "I want a number", returns it and counts it up; the name is ours)
    int next_id;
    // 0x24, the time left until the player counts as caught (PlukovnikuMamZmrdaPlayera cuts it to
    // POLICE_PLAYER_CAUGHT_TIME; ZacatekSmeny starts it at almost never)
    uint player_caught_time;
    // POLICE_SPEED_FACTOR's, 0 to 1 (the name is ours, after the command)
    float speed_factor;                 // 0x28
    // 0x2c, set by PS2's MakamSefe ("I'm working, boss"), which PanoveHrajeteSiNaPoldy returns (the name is ours)
    uchar on_duty;
    C_entity *customer;                 // 0x30, PS2's TuMasZakaznika's ("here's a customer for you")

public:
    // The methods in PS2's order (PS2 names, Czech; the parameters' names are ours)
    // The shift's start
    void ZacatekSmeny();
    // The next action's number ("I want a number"; 0x53bb50)
    int JaChcuCislo();
    // The action the actor is an officer of, NULL for none ("what am I doing, colonel"; 0x53bb60)
    ai_police_action *CoVlastneRobimPlukovniku(C_actor *actor);
    // The action of that number, NULL for none ("I have the number, give me the action"; 0x53bbf0)
    ai_police_action *MamCisloDejAkci(uint id);
    // The police told of the pedestrians made policemen (PS2's parameters): mode is a POLICEACT_* by car (or the
    // barricade)
    bool MamProVasAkciHosi(C_actor *actor, uint mode, std::vector<C_actor *> &actors, bool known, void *data);
    // An action done ("the action is finished, colonel")
    void AkceDokoncenaPlukovniku(ai_police_action *action);
    // Forgets the actor ("invalidate the actor"; 0x53c6f0), which C_entity::Update calls for an entity without a frame
    void ZinvalidujAktora(C_actor *actor);
    // The actions by the time passed, which C_game::Tick calls
    void Tick(uint time);
    // Whether player_caught_time is 0 ("colonel, you have the player in the cooler"), which CHANGE_MISSION asks
    bool PlukovnikuMasVChladkuPlajeraFrafera();
    // The colonel told the officer takes the actor off or arrests him ("colonel, I'd rather take him off / arrest him,
    // I won't be sorry"), that the officer has the dickhead and the others may leave him ("I have the dickhead, leave
    // him"), and that he has the player ("colonel, I have the player's dickhead")
    void PlukovnikuRadsiHoSejmemNebudemSeSrat(C_actor *actor);  // 0x53c910
    void PlukovnikuRadsiHoZatknemNebudemSeSrat(C_actor *actor);  // 0x53ca30
    void MamHoZmrdaUzHoNechte(C_actor *suspect, C_actor *officer);  // 0x53cb70
    void PlukovnikuMamZmrdaPlayera();   // 0x53cbe0
    // The police told of an actor's new state ("gentlemen, a change: arrest the bastard", "... kill the bastard")
    void PanoveZmenaZatkneteHoZmrda(C_actor *actor);
    void PanoveZmenaZabijteHoZmrda(C_actor *actor);
    // The police told an actor moves on or off a car ("gentlemen, the dickhead is moving his ass": the car he gets off,
    // NULL for on)
    // (force skips the sight test and writes the move down at once, every caller passes false: the name is a guess)
    void PanoveKokotPremistujePrdel(C_actor *actor, C_actor *car, bool force);
    // Whether they see the actor ("gentlemen, do you see the bastard or are you dumb"), to write him down ("gentlemen,
    // take out your notepads and write the bastard down"), whether an action after him has seen him lately
    // ("gentlemen, do you have your eyes on the bastard or are you staring at the girls"), whether someone goes after
    // him ("gentlemen, is someone going after the bastard"; PS2's takes a bool more)
    bool PanoveViditeZmrdaNeboSteTupci(C_actor *actor);
    void PanoveVytahneteBlokyAZapisteSiZmrda(C_actor *actor);
    bool PanoveMateOciNaZmrdoviNeboCumitePoBabach(C_actor *actor);
    bool PanoveJdeteNekdoPoZmrdovi(C_actor *actor);
    // "Gentlemen, I already warned the bastard" (0x53d420)
    void PanoveJaUzHoVarovalZmetka(C_actor *suspect, C_actor *officer);
    // Whether on_duty is set ("gentlemen, are you playing cops"), and its setter ("I'm working, boss"; 0x53d490)
    bool PanoveHrajeteSiNaPoldy();
    void MakamSefe(bool on);
    // Whether the actor may be hit ("I'm here, hit by the fuck"; the player's Collision and Hit ask it with his flag
    // set; the meaning is a guess)
    bool SemTrefenaLocklaKurva(C_actor *actor);
    // "All the poor sods stop" and "... disperse" (0x53d530, 0x53d610); whether the officers give the actor a ticket
    // ("lads, are you writing tickets"; 0x53d6e0, the meaning is a guess)
    void VseckyUbozakyStopni(C_actor *officer, C_actor *suspect);
    void VseckyUbozakyRozejdi(C_actor *officer, C_actor *suspect);
    bool HosiPrkynkujete(C_actor *actor);
    // A customer for the police's taxi driver ("here's a customer for you"): customer is set
    void TuMasZakaznika(C_entity *entity);
    // The shift's end
    void KonecSmeny();
    // Stops the motorized units
    void ZastavMotorizovaneJednotky();
    // "Crap away" (0x53d8b0)
    void SrackyPryc();

    // Accessors for the code outside the class (the names are ours): inline at every call, no copy of them is left
    float GetSpeedFactor() const
    {
        return speed_factor;
    }
};

// The police actions' vector (the board's actions) and the helpers the board's MamProVasAkciHosi reaches out of line:
// this file's (0x53da00-0x53e270), after its functions. The original's push_back goes through insert(P, 1, x), which
// constructs (the element's implicit copy constructor inlined in _Construct) and assigns the elements out of line
// (fill, copy_backward and _Construct are fastcall, YI)
// TEMPLATE: GAME 0x53da00
// ?size@?$vector@Uai_police_action@@V?$allocator@Uai_police_action@@@std@@@std@@QBEIXZ

// TEMPLATE: GAME 0x53da30
// ?insert@?$vector@Uai_police_action@@V?$allocator@Uai_police_action@@@std@@@std@@QAEXPAUai_police_action@@IABU3@@Z

// TEMPLATE: GAME 0x53dcf0
// ?_Ucopy@?$vector@Uai_police_action@@V?$allocator@Uai_police_action@@@std@@@std@@IAEPAUai_police_action@@PBU3@0PAU3@@Z

// TEMPLATE: GAME 0x53dd30
// ?_Ufill@?$vector@Uai_police_action@@V?$allocator@Uai_police_action@@@std@@@std@@IAEXPAUai_police_action@@IABU3@@Z

// TEMPLATE: GAME 0x53dd60
// ?fill@std@@YIXPAUai_police_action@@0ABU2@@Z

// TEMPLATE: GAME 0x53df40
// ?copy_backward@std@@YIPAUai_police_action@@PAU2@00@Z

// TEMPLATE: GAME 0x53e140
// ?_Construct@std@@YIXPAUai_police_action@@ABU2@@Z

// The element's implicit operator=, which copies the members' vector
// SYNTHETIC: GAME 0x53e270
// ??4ai_police_action@@QAEAAU0@ABU0@@Z
