#pragma once

#include "Main.h"

// The game's tables of materials, particles, items and voices (PS2 g_material.cpp), each a file read whole into an
// array: tables\materials.def, particles.def, predmety.def and voices.def. LoadMaterialsFromBin, which
// G_LoadSaveClass::Init calls, loads them, UnloadMaterials, which G_LoadSaveClass::Close calls, frees them. The tables'
// structs and their names are ours, after their files.

// The materials the code names (materialList's indices, g_collision_header::material; the names are ours, after
// materials.def's "Kovove konstrukce" (metal structures), "Sklo" and "CRASH COLLISION"): the airplanes'
// (C_airplane::GetMaterialID's) and those the shots treat apart
#define MAT_METAL_STRUCTURE 19
#define MAT_SHEET_METAL 20               // Drop_Out's parts (a bumper, a light...) are made of it
#define MAT_PASSENGER 35                // a rail vehicle's passenger or driver hit (the name is ours)
#define MAT_GLASS 24
#define MAT_WATER_DEATH 31              // "Voda Death": MovementIntern drowns the human
#define MAT_DEATH 40                    // "DEATH COLLISION": the player's fall fails the game
#define MAT_CRASH 41
#define MAT_MASLOVKA 43                 // "Maslovka": a strike on it makes no debris (C_human::AI)
// "Chodnik" (the sidewalk): the pedestrians wave at the player's taxi only on it (C_traffic_element::Tick)
#define MAT_SIDEWALK 3
// The only two C_car::ChcesMeSejmout takes under a wheel (the names are guesses, after C_car::LoadMaterials' list)
#define MAT_ASPHALT 1
#define MAT_RAILS 10
// The surfaces C_car::Update's force feedback and GetMaterialID name (by materials.def's Czech names; the names are
// ours): paving, grass, sand, soil, gravel, wood (by its percentage), a dirty alley and carpet
#define MAT_PAVING 2
#define MAT_GRASS 5
#define MAT_SAND 6
#define MAT_SOIL 7
#define MAT_GRAVEL 8
#define MAT_WOOD_0 13
#define MAT_WOOD_30 14
#define MAT_WOOD_70 15
#define MAT_DIRTY_ALLEY 37
#define MAT_CARPET 0x12

// A material of the scene's surfaces (materials.def), 0x170 bytes. The cars take their part (0x108 to 0x12c, which
// C_car::LoadMaterials copies and clamps into S_VEH_MATERIAL).
struct S_material_def
{
    char name[0x20];                    // 0x0, the editor's, in Czech ("Asfalt", "Trava", ...)
    int step_sound;                     // 0x20, the sound of a step on it (C_sound_table's id), 0 for none (ours)
    int shot_sound;                     // 0x24, the sound of a shot's hit (C_sound_table's id), -1 for none
    // 0x28, the sounds of a cartridge case and of a shotgun shell falling on it (C_sound_table's ids, C_cartridge::AI;
    // the names are ours)
    int cartridge_sound;
    int shell_sound;                    // 0x2c
    // 0x30, the sound of a strike on it (C_sound_table's id), by the weapon in the right hand: the others, items 3,
    // 0x19, 0x1d and 0x1f, items 0 and 2 (C_human::AI; the name is ours)
    int strike_sounds[3];
    // 0x3c, the texture of a shot's track on it (C_game::track_textures' index) and the model of its holes
    // (C_game::hole_models'), -1 for none
    int hole;
    int particle;                       // 0x40, the effects' particle of a shot's hit, -1 for none
    uchar unknown_44[0xc4];             // 0x44, zero in every entry of materials.def; nothing reads it
    float friction;                    // 0x108
    float bounce;                       // 0x10c
    float bump_flat_max;                // 0x110
    float bump_flat_min;                // 0x114
    float bump_len_max;                 // 0x118
    float bump_len_min;                 // 0x11c
    float bump_height_max;              // 0x120
    int wheel_fast_particle;            // 0x124
    int wheel_particle;                 // 0x128
    int body_particle;                  // 0x12c
    // 0x130, the sound of a grenade (a bottle) hitting it (C_sound_table's id, C_grenade::AI; the name is ours)
    int grenade_sound;
    uchar unknown_134[0x3c];            // 0x134, 15 ids 241 to 315 or -1 in the table; nothing reads them
};

// A particle emitter of the cars (particles.def), 0xa4 bytes: the model whose first frame is its particles' visual, and
// its I3D_emitor parameters (C_car::LoadParticles)
struct S_particle_def
{
    char name[0x20];                    // 0x0, the model ("smoke_particle2.I3D")
    uint emit_time;                     // 0x20, PP_EMIT_TIME
    uint emit_time_rnd;                 // 0x24
    uint life_time;                     // 0x28
    uint life_time_rnd;                 // 0x2c
    float grow_1;                       // 0x30
    float grow_2;                       // 0x34
    float pos_rnd;                      // 0x38
    float dir_rnd;                      // 0x3c, passed converted to an integer, where the emitter takes its bits
    uint dir_time;                      // 0x40
    uint dir_time_rnd;                  // 0x44
    float dir_time_stray;               // 0x48
    float fade_in;                      // 0x4c
    float fade_out;                     // 0x50
    float velocity[3];                  // 0x54
    float velocity_end[3];              // 0x60
    uint flags;                         // 0x6c, PP_FLAGS
    int max_particles;                  // 0x70
    bool velocity_world, velocity_end_world;    // 0x74, both true in the table (the names are a guess)
    uint unknown_78;                    // 0x78, 0 or 1 in the table; nothing reads it
    float rot_speed_1;                  // 0x7c
    float rot_speed_2;                  // 0x80
    float scale;                        // 0x84
    uint unknown_88;                    // 0x88, 0 or 1 in the table; nothing reads it
    float color[3];                    // 0x8c
    float color_end[3];                 // 0x98
};

// A voice (voices.def), 0xa4 bytes (the members' names are ours): what C_human::NewScream says
struct S_voice_def
{
    uint priority;                      // 0x0, a voice of a higher one interrupts it (50 for most)
    // 0x4, its wave files' numbers ("%08lu.wav") in each of the humans' voices (C_human::voice_type), 0 for none
    uint sounds[40];
};

// S_item_def::flags (the name is a guess): what G_Inventory::HaveSomeWeapon tests, which the scripts' ANYWEAPONINHAND
// and ANYWEAPONININVENTORY pass
#define ITEMF_WEAPON 0x20
// The weapons for close quarters: the knuckleduster, the knife, the bat and the like (the name is a guess). G_Inventory
// keeps the items of ITEMF_WEAPON or ITEMF_MELEE in its pockets, the others in its items.
#define ITEMF_MELEE 0x4
// Each one an item of its own: of a weapon without it, one the inventory has already takes the new one's ammunition
// (G_Inventory::DobijNaboje; the name is a guess)
#define ITEMF_NO_MERGE 0x2000
// A big item, which G_Inventory holds only in the hand or in big_weapon: the long weapons, the bat, the bucket (the
// name is a guess)
#define ITEMF_BIG 0x200000
// A big weapon short enough for big_weapon where the inventory can't have a big one, the sawed-off shotgun (the name
// is a guess)
#define ITEMF_SHORT 0x40000
// The weapons that kill at close range (C_human::Hit: a shot from within 3 kills, from within 5 throws the human
// down; the name is a guess)
#define ITEMF_CLOSE_RANGE 0x2
// The weapon has a sniper's scope (the Mosin-Nagant's): C_human::ChangeWeaponModel turns the player's sniper mode off
// for any other (the name is a guess)
#define ITEMF_SCOPE 0x4000
// The items that never go into the hand, the keys and the documents (G_Inventory's; the name is a guess)
#define ITEMF_NOT_IN_HAND 0x100
// The weapons whose reload (G_Inventory::Nabij) throws away what was left in them (the name is a guess)
#define ITEMF_MAGAZINE 0x2000000
// The items the gun shop doesn't sell (GM_GunShop::OnCreate): all but the bat, the revolvers, the Colt 1911, the
// Thompson, the pump shotgun and the Springfield (the name is a guess)
#define ITEMF_NOT_SOLD 0x800000

// Weapons of gameItemTable (predmety.def), by their names there: the parts of their models C_human's weapon effects
// move ("cylinder", "zaver1", "clip", "foregrip", "hlavne") follow them
#define GAMEITEM_KNUCKLEDUSTER 2        // "Knuckleduster"
#define GAMEITEM_KNIFE 3                // "Knife"
#define GAMEITEM_BASEBALL_BAT 4         // "Baseball Bat"
#define GAMEITEM_MOLOTOV 5              // "Molotov cocktail"
#define GAMEITEM_COLT_DETECTIVE 6       // "Colt Detective Special"
#define GAMEITEM_SW_MAGNUM 7            // "S&W model 27 Magnum"
#define GAMEITEM_SW_MP 8                // "S&W model 10 M&P"
#define GAMEITEM_COLT_1911 9            // "Colt 1911"
#define GAMEITEM_THOMPSON 10            // "Thompson 1928"
#define GAMEITEM_SHOTGUN 11             // "Pump shotgun", which reloads a shell at a time
#define GAMEITEM_SAWED_OFF 12           // "Saw off shotgun"
#define GAMEITEM_SPRINGFIELD 13         // "US Rifle M1903 Springfield"
#define GAMEITEM_MOSIN_NAGANT 14        // "Mosin-Nagant 1891/30"
#define GAMEITEM_GRENADE 15             // "Grenade"
// Other items C_human::DropOutItems gives a falling sound of their own
#define GAMEITEM_BUCKET 17              // "Bucket"
#define GAMEITEM_FLASHLIGHT 18          // "Flashlight"
#define GAMEITEM_BAR 20                 // "Bar"
#define GAMEITEM_CROWBAR 25             // "Crowbar"
#define GAMEITEM_BOARD 28               // "Deska"
#define GAMEITEM_BOTTLE 29              // "Bottle"
#define GAMEITEM_SWORD 31               // its name is a single byte, 0x85: the text database's "Sword", 2swr.i3d
#define GAMEITEM_DOG_HEAD 32            // the head a dog loses, which C_dog::LoseHead throws (the name is ours)

// gameItemTable's item 0, "Prazdne ruce" (empty hands): no item, the fists (the name is ours)
#define GAMEITEM_NONE 0

// gameItemTable's first item, "Special Action (nesahat!!!)" ("don't touch"), which C_human::ChangeState puts on a dead
// body's using objects, with USING_ACTION_SEARCH_DEAD_BODY and _MOVE_DEAD_BODY where a weapon has its ammunition
// (the name is ours)
#define GAMEITEM_SPECIAL_ACTION 1

// gameItemTable's first item that is one, after those two (the name is ours): the gun shop's list starts there
#define GAMEITEM_FIRST 2

// A step of what a weapon's fire does (the struct's and the members' names are ours): an item's list (S_item_def's
// fire) and the hands' own, PS2's _fire_action_*_ lists, file statics of C_human.cpp; each list ends with
// FIRE_ACTION_END. C_human keeps the step it is at and the time left of it.
struct S_fire_action
{
    int action;                         // 0x0, FIRE_ACTION_*
    ushort time;                        // 0x4, in milliseconds, as PS2's (C_human::AI and Do_Reload read a word)
};
#define FIRE_ACTION_END 3               // the lists' last step (the name is ours)
// The other steps (C_human::AI; the names are guesses): the reload's animation and the ammunition reloaded at the
// end, skipped while the weapon has rounds or there are none in reserve (the weapons' lists have it after the shot
// with their reload's time, 3 to 4.2 seconds, the pump shotgun's 0.4 a shell); a cartridge thrown out; the time
// counted again
#define FIRE_ACTION_RELOAD 1
#define FIRE_ACTION_CARTRIDGE 2
#define FIRE_ACTION_RESTART 4

// S_item_def::kind, C_human::weapon_kind (the names are ours, after the items of each kind and their animations):
// the fists strike, and so do the knuckleduster, the knife and the bat; the pistols, the rifles and the Thompson or
// a shotgun shoot (the last two with both hands), a grenade or a Molotov cocktail is thrown
#define WEAPON_KIND_FISTS 0             // "Prazdne ruce" (empty hands) and the items that aren't weapons
#define WEAPON_KIND_PISTOL 1            // the revolvers and the Colt 1911
#define WEAPON_KIND_RIFLE 2             // the Springfield and the Mosin-Nagant ("puska")
#define WEAPON_KIND_SMG 3               // the Thompson and the shotguns ("sapik")
#define WEAPON_KIND_THROWN 4            // the Molotov cocktail and the grenade
#define WEAPON_KIND_KNUCKLEDUSTER 5     // boxes, as the fists
#define WEAPON_KIND_KNIFE 6             // the knife and the bottle ("nuz"): breaks no glass
#define WEAPON_KIND_BAT 7               // the bat, the bar, the crowbar, the board ("basb"): breaks crash objects
// S_item_def::gun_anim and fire_anim, the number of the weapons' animations gun0%i (the names are ours, after the
// items that have them)
#define GUN_ANIM_COLT_1911 1
#define GUN_ANIM_REVOLVER 2             // the Colt Detective Special and the two S&W
#define GUN_ANIM_RIFLE 3
#define GUN_ANIM_THOMPSON 4             // fire_anim: the corner fire has an animation of its own for it
#define GUN_ANIM_SAWED_OFF 7
#define GUN_ANIM_SHOTGUN 8              // the pump shotgun, which reloads a shell at a time

// An item (predmety.def, "items"), 0xbc bytes, not read yet but its flags
struct S_item_def
{
    char name[0x20];                    // 0x0, the item's name in the table ("Knuckleduster", "Colt 1911")
    uint flags;                        // 0x20, ITEMF_*
    char model[0x28];                   // 0x24, the weapon's model, the file ChangeWeaponModel opens (the name is ours)
    int gun_anim;                       // 0x4c, the number of the reload's animations, gun0%i (the name is ours)
    // 0x50, the number of the fire's animations, gun0%i ... Fire.i3d (C_human::Shooting), GUN_ANIM_*: the corner fire
    // has an animation of its own for GUN_ANIM_THOMPSON (the name is ours)
    int fire_anim;
    uint sound;                         // 0x54, the weapon's, the sound table's (NOTE_WEAPON_SOUND; the name is ours)
    // 0x58, the weapon's reload sound, one of the sound table's "Reload" group, which C_human::ChangeWeaponModel
    // gives C_human::reload_sound (the name is ours)
    uint reload_sound;
    // 0x5c, the weapon's kind, WEAPON_KIND_*, C_human::weapon_kind's (the name is ours)
    int kind;
    // The most ammunition in the weapon and in reserve, which C_human::InventoryTruncate cuts an item's to (the names
    // are ours)
    uint ammo_max;                      // 0x60
    uint spare_max;                     // 0x64
    uchar unknown_68[4];                // 0x68, a float 253 in the firearms' entries; nothing reads it
    float min_range;                    // 0x6c, below best_range and range (the name is a guess)
    float best_range;                   // 0x70, PS2's WeaponGetBestRange
    // The shot's (C_human::Shooting; the names are ours): its range, the length of the line C_game::NewShoot follows,
    // and its power, NewShoot's and a railway vehicle's hit's damage
    float range;                        // 0x74
    float power;                        // 0x78
    uchar unknown_7c[8];                // 0x7c, two floats 200 in item 31 only; nothing reads them
    // What a shot adds to the player's recoil (C_player::ShootDeAimed), and the weapon's accuracy: a shot strays
    // from its line by up to 1 - accuracy times the human's shooting (HUMAN_PROPERTY_SHOOTING; the names are ours)
    float recoil;                       // 0x84
    float accuracy;                     // 0x88
    S_fire_action fire[6];              // 0x8c, the weapon's fire steps, which C_human's Shooting and Do_Reload follow
};

// The tables (PS2 names) and their sizes in entries
extern S_voice_def *gameVoices;
extern uint numOfGameVoices;
extern S_item_def *gameItemTable;
extern uint numOfGameItems;
extern S_particle_def *gameParticleTable;
extern uint numOfGameParticles;
extern S_material_def *materialList;
extern uint numOfMaterials;

// Reads the four tables (PS2's names); false if a file is missing, the tables before it read
bool LoadMaterialsFromBin();
// Frees them
void UnloadMaterials();
