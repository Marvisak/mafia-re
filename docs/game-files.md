# Game.exe source files

A map of Game.exe's code by source file, which the files in `game/` follow. Each file's header comment gives its range,
its order and what is left in it. Addresses are in `target/Game.orig.exe`. The table names the files without their
folders; `game/CMakeLists.txt` lists them in this order. `tools/filestatus.py GAME` reads the table's Range and File
columns and reports, file by file, what is left before the file matches the original.

## Method

- **The marker.** Every game file includes `<string>`, which gives it a guarded initializer of the template static
  `std::ctype<unsigned short>::id`. The initializer tests a guard byte all files share (`0x6d8a48`), then jumps to a
  helper that registers an empty destructor helper (`0x404990`) with `atexit`. VC6 emits it after everything else in
  a file, so it closes the file's code. Only the precompiled headers' deferred inline functions (`/YX`) can follow it
  (see file 26).
- **The table.** 116 entries of `.CRT$XCU` are these markers, one per file, from `0x401000` to `0x60fc00`. The game's
  code ends at `0x60fc30`, where LS3DF's import thunks begin. One more entry, `0x6101af`, is the C++ library's own,
  past the thunks.
- **Ranges.** A range runs from the end of the previous file's marker to the end of this one's. Out-of-line inline
  and template functions sit in the range of the first file that has them, since the linker keeps the first copy of a
  COMDAT. A range of 0x2c bytes holds nothing but a marker: a file whose code is gone.
- **Files without a marker.** The Rich header lists 118 objects of the game's own, so two files don't include
  `<string>`. One is most likely `C_chunk.cpp` (range 6); the other hasn't been found.
- **Names.** The game has no `__FILE__` strings and no `Class::Function` messages, so the names come from the PS2
  build's `__sinit_<file>.cpp`. PS2 lists its game files alphabetically, case-insensitively, as a VC6 project does.
  The PC's order as a whole isn't PS2's (`C_mission`, PS2's Mission.cpp, comes before `Main.cpp`, and the menus after
  it), but it is alphabetical in runs: the actors' constructors put PS2's files in order through files 3 to 48 and 78
  to 87. So a PC only file within a run gets a name that sorts between its neighbours'.
- **PS2's files whole.** Every PS2 game file has a `__sinit_` (the math header's statics need one), so PS2's list is
  complete, and `tools/ps2fn.py --file <name>` lists a PS2 file's functions. A PC file is PS2's where the functions
  are (`multiloop.cpp`, `g_shot.cpp`, `C_smoke_trail.cpp`, which had names of ours before); one whose code no PS2
  file has, or that holds nothing, keeps a name of ours.

## The map

*File*: a `?` marks a name that the code doesn't settle, *(ours)* a name of ours. *Written*: `whole` means every
function of the file has source, matched or not (it does in every file, one per part of file 6). *Evidence*: what identifies the file; *first* means the range starts with it.

| # | Range | Size | File | Written | Evidence |
| --- | --- | --- | --- | --- | --- |
| 1 | `401000–40102c` | 0x2c | `__mem_dbg__.cpp`? | whole | no code, only the marker: the first file in PS2's order, the memory debugger a release build compiles out. As the first object its default-library requests give the link's order (libcp, IJoy, rw_data, then LIBC) |
| 2 | `401030–404cdc` | 0x3cac | `m_cache.cpp`? | whole | `C_cache_base_block`, the city's base blocks (PS2's m_cache.cpp names its helper structs); `base_cache`'s initializer starts it. Then the first copies of `C_str`'s members and the caches' templates |
| 3 | `404ce0–40938c` | 0x46ac | `C_actor.cpp` | whole | PS2's file (`InitAnimIndex`): the actors' cutscene functions (PC only) first, the constructor `405d20` (vtable `623248`) |
| 4 | `409390–40df6c` | 0x4bdc | `C_airplane.cpp` | whole | PS2's file in PS2's order: the constructor `409390` (vtable `623318`) first, the flight, the propellers, the engines' smoke (`GetEnginesPosLocal`, PC only, after `GetEnginesPos`) and sounds; header inline copies the budget left out of line among them |
| 5 | `40df70–411bdc` | 0x3c6c | `C_animations.cpp` | whole | `C_animations_machine_de_luxe`; the initializer of `tracks` first |
| 6 | `411be0–41234c` | 0x76c | `C_chunk.cpp` (ours), then `C_blood.cpp` | whole, whole | `C_chunk::OpenFile` (`411be0`), the chunks' one method that isn't inline, in a file without a marker; then PS2's C_blood.cpp from `C_blood::Tick` (`411e30`) |
| 7 | `412350–413d8c` | 0x1a3c | `C_bottle.cpp` | whole | constructor `412350` (vtable `6233f0`) first |
| 8 | `413d90–41bb4c` | 0x7dbc | `C_dyn_object.cpp` (ours) | whole | a PC only actor (type 9), a rigid body with its own physics: the gravity vector's `$E` first, the constructor `418930` (vtable `6234f8`) after the physics' functions, `AI` (`419c70`, the sub-steps) last but for the save and record functions |
| 9 | `41bb50–42e23c` | 0x126ec | `C_car.cpp` | whole | PS2's file in PS2's order: the force feedback's velocity (the first `$E`), the constructor `41bb80` (vtables `623618`, `6236b0`), `Init`, the tables, the seats, the tuning levels, the force feedback effects (PC only), the actor's life, the collisions, the vehicle's callbacks, the saved structure, the car encyclopedia's models, the saved games and the cutscenes' records (PC only), `CbEnumRoof`; `C_actor::GetRecordRot`'s copy `42cc20` after `GetRecordPos`; the vector helpers last |
| 10 | `42e240–4307cc` | 0x258c | `C_car_ex.cpp` | whole | PS2's file in PS2's order: the trucks one can stand on, the constructor `42e240` (vtable `6237d8`) first, GameInit's walk of the model's frames (`cbEnumProp`, PS2's `S_hlp`), the people on the back, `Update`; the flaps' and exhaust parts' vector templates last |
| 11 | `4307d0–430b9c` | 0x3cc | `C_cartridge.cpp` | whole | the cartridge cases: constructor `4307d0` (vtable `623880`, a `C_bottle`) first |
| 12 | `430ba0–43286c` | 0x1ccc | `C_crash_obj.cpp` | whole | PS2's file in PS2's order: the pieces crashes break off, the helpers that create them first (`ModelColiisionsOFF`, `CreateCrashActors`, `CreateCrashModel`, each `S_hlp` a local struct of the function before it), then the constructor `431b40` (vtable `623918`) and its methods |
| 13 | `432870–433fdc` | 0x176c | `C_detector.cpp` | whole | constructor `432880`, after `432870`, file 12's: `C_crash_obj::GetMaterialID`'s copy, which `/YX` puts after a file's marker; vtables `6239b0` and `623a48` (a `C_program` as its second base) |
| 14 | `433fe0–43923c` | 0x525c | `C_dog.cpp` | whole | PS2's file in PS2's order (without its ChangeSceneInit/Done): the constructor `434030` (vtable `623a70`) after file 13's five in-class copies, the dog's AI, path and paw prints, `dog_notify_callback`; `C_web_node::GetPos`'s copy and the blocked ways' `insert` last |
| 15 | `439240–43bd8c` | 0x2b4c | `C_door.cpp` | whole | constructor `439290` (vtable `623b20`), after `439240`, file 14's: a copy of the precompiled headers' inline functions that `/YX` puts after a file's marker. `43bce0` and `43bd30` are `I3d_frame.h`'s `SetRot` and `GetHRBoundVolume(I3D_bvolume &)`, deferred by `/YX` |
| 16 | `43bd90–4435ac` | 0x781c | `C_driver.cpp` | whole | the cars' AI driver, PS2's file in PS2's order: constructor `43bd90` first, `Tick` (`43c4f0`) and its helpers, the path's `size()` (`4431a0`) and `insert(P, n, x)` with its helpers (`4431d0`–`443573`) last |
| 17 | `4435b0–443a2c` | 0x47c | `C_drop_in_weapon.cpp` | whole | the weapons put down: constructor `4435b0` first |
| 18 | `443a30–44442c` | 0x9fc | `C_DropOut.cpp` | whole | PS2's file after `C_drop_in_weapon.cpp`: the parts that fall off the cars, constructor `443a30` (vtable `623cc0`) first; `PlayStep` (`443ff0`, PC only) is `C_dyn_object`'s too, folded |
| 19 | `444430–44525c` | 0xe2c | `C_ff_manager.cpp`? | whole | the force feedback: its effects' classes first (`S_effect`'s constructor `444440`, vtables `623d58`–`623d68`), then Main.cpp's `ff_manager` (constructor `444630`) |
| 20 | `445260–44584c` | 0x5ec | `C_grenade.cpp` | whole | constructor `445260` (vtable `623d70`) first |
| 21 | `445850–44602c` | 0x7dc | `C_irenka.cpp` | whole | the road blocks' spike strips, PS2's file with the PC's `Activate` after `Deactivate`: constructor `445850` (vtable `623e08`) first |
| 22 | `446030–446f1c` | 0xeec | `C_movement.cpp`? | whole | PS2's file in this place if the order holds: the humans' movement, `HumanLookTo` (`446030`) and `HumanMoveTo` (`446470`) in PS2's order |
| 23 | `446f20–44856c` | 0x164c | `C_Particle.cpp`? | whole | the effects' particles (the class's name is PS2's) |
| 24 | `448570–448efc` | 0x98c | `C_ParticleEmitter.cpp`? | whole | the effects' emitters: the destructor `448570` first |
| 25 | `448f00–44b4cc` | 0x25cc | `C_effects.cpp` (ours) | whole | the effects of `tables\effects.tbl` (PC only), where PS2's C_ParticleManager.cpp sorts: the initializers of the free lists first |
| 26 | `44b4d0–44c51c` | 0x104c | `C_ParticleType.cpp` (ours) | whole | the emitters' parts (PC only), from `44c0d0`. `44b4d0–44c0cf` is file 25's: the copies of the precompiled headers' inline functions that `/YX` puts after a file's marker |
| 27 | `44c520–459e8c` | 0xd96c | `C_person_traffic.cpp` | whole | the pedestrians, in PS2's order: the vectors' initializers, `C_don_ocas` (constructor `44c640`, vtable `623ef8`), `C_traffic_generator` (constructor `44d410`, vtable `623fa0`), `C_traffic_element` (constructor `4513a0`); `S_vector::operator-=`'s copy after `Tick` |
| 28 | `459e90–460a1c` | 0x6b8c | `C_PhThings.cpp` | whole | `C_PhThing`, the boxes' and wheels' physics, the base of the public physics, `C_box_new`, `C_crash_obj` and `C_drop_in_weapon`: constructor `459e90` (vtable `624088`) first. `45d1f0` and `45ed00` are `I3d_math.h`'s `S_vector` inlines after their first callers, `460980–4609ef` `I3d_frame.h`'s `SetPos` and `SetDir1`, deferred by `/YX` |
| 29 | `460a20–460a4c` | 0x2c | `unnamed_29.cpp` (ours) | whole | no code, only the marker: a file that includes `<string>` and has nothing else on the PC; nothing in the binary names it (between C_PhThings.cpp and C_program.cpp, which no PS2 file sorts between). Its include lines are C_program.cpp's first ones: that file used its precompiled header |
| 30 | `460a50–47c31c` | 0x1b8cc | `C_program.cpp`? | whole | the scripts: `change_progs`' initializer first, the constructor `460ad0` (vtable `624858`), the interpreter `Process` (`46d3b0`). `47a070–47c31c` are `Process`'s out-of-line copies of the inline functions it calls, in header order: the precompiled header's (file 29's) and, among them, the file's own further headers' |
| 31 | `47c320–47c53c` | 0x21c | `C_public_physics.cpp` | whole | the initializer of its temporary things first, the constructor `47c3a0` (vtable `6248f8`) |
| 32 | `47c540–48192c` | 0x53ec | `C_pumper.cpp` | whole | the petrol pump attendants, in PS2's order (PS2's empty `Death` isn't on the PC): constructor `47c540` (vtable `624990`) first, `pumper_notify_callback` (`4809c0`) after `CanPump`, `vector<S_itm>::erase`'s copy `481890` last |
| 33 | `481930–48268c` | 0xd5c | `C_racing_optimal_path.cpp` | whole | `C_racing`'s segments of the circuit (PS2's file of `CreateSegments`, `LoadSegments`, ..., after `C_pumper.cpp` as the names sort): `C_racing_osegment`'s constructor `481930` first |
| 34 | `482690–4826bc` | 0x2c | `C_rail_traffic.cpp` | whole | no code, only the marker: PS2's C_rail_traffic.cpp, the one PS2 file that sorts between C_racing_optimal_path.cpp and C_railway.cpp; its content isn't on the PC |
| 35 | `4826c0–49908c` | 0x169cc | `C_railway.cpp` | whole | the rail vehicles, in PS2's order (PS2's `__sinit_C_railway.cpp` constructs the statics): the seats (`S_RailSeats`), the passengers (`S_rail_human`) and their update, the statics' initializers, `C_railway` (constructor `4865b0`, vtable `624a70`), its entries, doors, windows and the dummies' callbacks; `g_collision::TestSphereCurve` (`497710`) among them |
| 36 | `499090–499b3c` | 0xaac | `C_rmorf.cpp` | whole | `missions\%s\rmorf.bin`: the initializer of a global `C_rmorf` first |
| 37 | `499b40–4a031c` | 0x67dc | `C_shvestky.cpp` | whole | the police, in PS2's order: constructor `499b40` first, `S_shvestky`'s destructor `49a120` after `GameDone`, `Tick` (PS2's `TestOverRed` and `CreateShvestkyTest` inline) with `I3d_math.h`'s `S_vector2` and `S_vector` copies after it (`49b7a0–49b853`), the road blocks' `CreateIris`, `CreateEnemy` and `CreateRoadBlock` (PC only) after `CreateCar`, `GetTempIris` (PC only) after `GetFreeEnemy`, `C_shvestky::AddNasrany` (PC only) before `S_shvestky`'s, `C_roads::GetPos`'s copy `4a02a0` last |
| 38 | `4a0320–4aa2ac` | 0x9f8c | `C_sledovacka.cpp` | whole | the chases: constructor `4a0320` first |
| 39 | `4aa2b0–4aa48c` | 0x1dc | `C_smoke_trail.cpp` | whole | PS2's file, between C_sledovacka.cpp and C_trf_c.cpp as here: `C_smoke_trail` (actor type 0xf), a `C_bottle` that `C_game::NewSmokeTrail` throws up from an explosion (2stone.i3d on the PC), `AI` and `GameInit` as PS2's; constructor `4aa2b0` (vtable `624c00`) first |
| 40 | `4aa490–4bc35c` | 0x11ecc | `C_trf_c.cpp` | whole | the traffic's `C_traffic_car`, in PS2's order: the initializers of six vectors (`v_elems_external`, `v_bridges`, `v_elems`, `v_elems_parking`, `v_car_corovacka`, `v_mafian`), constructor `4aa7a0` (vtable `624c98`), `S_ELEMENT`'s destructor `4ab900` after `DeactivateElem`, `ActivateElems` with `S_vector2::Intersection`'s copy `4af150` after it (`road_web.h`), `GetNewPosInfo`, `FindLastCrossing`, `AI`, then `PrepareNextDir`, `ClearBlocking` (inline: `DeactivateElem` inlines it, `AI` calls its copy) and `LockCrossing` (PS2 has the first two before `AI`), `S_ELEMENT`'s constructor `4b8000` after `GameInit`, the templates after `SaveGameLoad` (`4bc1c0`–`4bc32a`) |
| 41 | `4bc360–4bd64c` | 0x12ec | `C_turnout.cpp` | whole | the rails' switches, in PS2's order: constructor `4bc360` (vtable `624d58`) first |
| 42 | `4bd650–4d34ac` | 0x15e5c | `C_Vehicle.cpp` | whole | the vehicles' shared part, in PS2's order: `col_resp`'s empty initializer (BodyCollision's last hit, `4bd650`, first) and the tables' initializers (`v_tyre`, `v_materials`, `v_particle`, the sectors), constructor `4bd8f0` (vtable `624df0`), `Init` and `InitRest` (PC only, PS2's `Init` split in two), the axles, the lights, the destructor (PS2's `CloseVehicle`), the resets, `GameInit`, the tables, `InitCar`, the controls' setters, the forces and collisions, the seats' masses, the recordings' packed positions, the doors, the dynamic collisions, the sectors, `CalmVehicle`, the saved state, the frame enumerations' callbacks and the `SetCallback*` setters |
| 43 | `4d34b0–4df99c` | 0xc4ec | `C_Vehicle_effects.cpp` | whole | the vehicles' effects, PS2's file in PS2's order: the skid marks (`Slaif`), the deform zones and the damage, the axles, the doors and windows, `DoLights` (so large that VC6 inlines nothing: `vector<S_LIGHT>::operator[]` `4df940` and `vector<S_LPROJECTOR>::operator[]` `4df950` are its out-of-line copies), the strips, the wheels' steering and turning, the particles; PS2's `UpdateDeformPart` isn't on the PC |
| 44 | `4df9a0–4eac6c` | 0xb2cc | `C_Vehicle_kernel.cpp` | whole | the vehicles' physics, PS2's file in PS2's order: `Tick` and `Update` first, the engine (`MotorForce`, `ComputeMoment`, `MotorRot`, `Engine`), `Move`, `DoWheelsCollision` and `BodyCollision` (its two function-static vectors' destructors `4ea9c0`, `4ea9e0`), a vector insert's copy `4eaa00` |
| 45 | `4eac70–4efb3c` | 0x4ecc | `C_Vehicle_sounds.cpp` | whole | `C_Vehicle`'s sounds, in PS2's order from `InitSounds` (`4eac70`) to `SoundOff`, then `SetSoundVolume` (PC only), `OpenSnd`, `SoundInit`, `ISND_source::GetFileName`'s copy and `ReleaseSounds` |
| 46 | `4efb40–4f1b4c` | 0x200c | `controls.cpp` (ours) | whole | the player's controls, Main.cpp's `controls` (PC only): constructor `4efb40` first |
| 47 | `4f1b50–4f5dbc` | 0x426c | `C_wagon.cpp` | whole | the elevated railway's scripted train, in PS2's order: constructor `4f1b50` (vtable `624e78`) first, then C_railway's twins (`IsStopPoint` folded with C_railway's), GameInit's local `S_hlp::cbEnumFrame` after GameInit |
| 48 | `4f5dc0–4f6a2c` | 0xc6c | `console.cpp`? | whole | the console and its font (editfont.bmp, fnt_matrix.bin), PS2's functions in PS2's order; a second vector's initializer (`4f69a0`, `.bss` `63da10`, which nothing reads) right after the last one |
| 49 | `4f6a30–4f6a5c` | 0x2c | `unnamed_49.cpp` (ours) | whole | no code, only the marker: a file that includes `<string>` and has nothing else on the PC; nothing in the binary names it (between console.cpp and jp_ai_actor_history.cpp, where many PS2 files sort) |
| 50 | `4f6a60–4f802c` | 0x15cc | `jp_ai_actor_history.cpp` | whole | what the AI's entities remember of the other characters, `ai_logs` and `ai_character_log`, PS2's functions in PS2's order: `NewContact` `4f6a60` first, the vector's insert `4f7cf0` last |
| 51 | `4f8030–4f86af` | 0x680 | `jp_ai_checkbuild.cpp`? | whole | PS2's first three functions in PS2's order (`TestSpace8RExt`, `RotateVect`, `GetOrientation`; PS2's others are in file 52's range), then `I3d_math.h`'s game-only `operator*(float, S_vector)` (`4f8430`), kept out of line by code the linker dropped; the marker (`4f8460`) comes after the file's own code but before the initializers of `Dir8TableN` (`4f8490`) and `Dir8Table` (`4f85a0`), which the table lists first: they are this file's |
| 52 | `4f86b0–5053fc` | 0xcd4c | `jp_ai_checkpoints.cpp` | whole | PS2's file in PS2's order: `ai_wayfind`'s searches and `ai_path`'s walking. First the initializer of `UP`, then what PS2 has at the end of its jp_ai_checkbuild.cpp (`GetBoundPoints2D` `4f86e0`, the `fx*` callbacks, `ai_check_desc`'s unpacking); PS2's `isInBound` and `ai_path`'s `operator new` and `delete` aren't on the PC; the path's vectors' helpers last (`504d60`–`5053c3`) |
| 53 | `505400–53038c` | 0x2af8c | `jp_ai_entity.cpp` | whole | the AI's humans, `C_entity`: constructor `5071a0` (vtable `625090`); its senses, logs, character, fights, talk and jobs |
| 54 | `530390–53857c` | 0x81ec | `jp_ai_groups.cpp`? | whole | the AI's groups, following and fights, PS2's functions in PS2's order |
| 55 | `538580–538c7c` | 0x6fc | `jp_ai_main.cpp`? | whole | only `AIManager`'s initializer, constructor and destructor |
| 56 | `538c80–53e4ac` | 0x582c | `jp_ai_prislusnici.cpp`? | whole | the police's actions (`ai_police_action`) and their notice board (`ai_police_nastenka`), in PS2's order |
| 57 | `53e4b0–53ef4c` | 0xa9c | `jp_ai_segments.cpp`? | whole | the AI's segments (`check_seg`, `check_seg_clusters`), in PS2's order |
| 58 | `53ef50–53ef7c` | 0x2c | `unnamed_58.cpp` (ours) | whole | no code, only the marker: a file that includes `<string>` and has nothing else on the PC; nothing in the binary names it (between jp_ai_segments.cpp and Mission.cpp). PS2 has three files there: Load_progress.cpp and Main.cpp (90 and 91 here) and MemoryCard.cpp, its memory card functions (`MC_Process`, `MC_SaveData`, …), which would leave only the marker on the PC: one of 58 and 59 is likely MemoryCard.cpp |
| 59 | `53ef80–53efac` | 0x2c | `unnamed_59.cpp` (ours) | whole | no code, only the marker: a file that includes `<string>` and has nothing else on the PC; nothing in the binary names it (as 58) |
| 60 | `53efb0–54913c` | 0xa18c | `Mission.cpp`? | whole | `C_mission`: constructor `53f010`, `Open` (`5409d0`), `OpenBin` (`541030`) |
| 61 | `549140–549e9c` | 0xd5c | `multiloop.cpp` | whole | PS2's file, between Mission.cpp and pathweb.cpp as here, its seven functions in PS2's order: `OpenMenuScene` (`549140`) first, `PlayMovie` (PS2's takes a bool, which of two videos), `GameLoopSingle1` (`5493d0`), `RunRacing` (`549920`), `ExecuteRacingMenu` (`549b80`) and mission 6's race (`RacingMisse06`, `RacingMisse06ExecuteLoop`); the PC's own `StartPodiumCutscene` and `EndPodiumCutscene` after `PlayMovie` |
| 62 | `549ea0–549ecc` | 0x2c | `unnamed_62.cpp` (ours) | whole | no code, only the marker: a file that includes `<string>` and has nothing else on the PC; nothing in the binary names it (between multiloop.cpp and pathweb.cpp, where no PS2 file sorts; 62 to 66 are five of them in a row) |
| 63 | `549ed0–549efc` | 0x2c | `unnamed_63.cpp` (ours) | whole | no code, only the marker: a file that includes `<string>` and has nothing else on the PC; nothing in the binary names it (as 62) |
| 64 | `549f00–549f2c` | 0x2c | `unnamed_64.cpp` (ours) | whole | no code, only the marker: a file that includes `<string>` and has nothing else on the PC; nothing in the binary names it (as 62) |
| 65 | `549f30–549f5c` | 0x2c | `unnamed_65.cpp` (ours) | whole | no code, only the marker: a file that includes `<string>` and has nothing else on the PC; nothing in the binary names it (as 62) |
| 66 | `549f60–549f8c` | 0x2c | `unnamed_66.cpp` (ours) | whole | no code, only the marker: a file that includes `<string>` and has nothing else on the PC; nothing in the binary names it (as 62) |
| 67 | `549f90–54d31c` | 0x338c | `pathweb.cpp` | whole | PS2's file, after Mission.cpp as here: the walking web (`C_web_node`, `C_web_path`, vtable `6251f8`) and its pathfinding (`FindPath`, `FindPathCompFunc`, `nodeproc`); the node's destructor first, the inline constructors' copies last |
| 68 | `54d320–55997c` | 0xc65c | `racing.cpp` | whole | PS2's file in PS2's order: `C_best_time`, `C_circuit`, `C_champ_circuit`, `C_championship`, `C_opponent` and `C_racing` (constructor `551830`), the opponents' driving round other cars and recovering, the race's tick, gates and results; the racing menus' in-class name functions after their constructors' callers |
| 69 | `559980–559ccc` | 0x34c | `RamCompress.cpp` | whole | PS2's `Compress` (`559980`), the saved cars' run-length compression and its only function, PS2's file name sorting between `racing.cpp` and `road_web.cpp` |
| 70 | `559cd0–55cf3c` | 0x326c | `road_web.cpp` | whole | PS2's file, in PS2's order: `C_roads` (vtable `625370`), road.bin's crossings and nodes and the paths the traffic and the chases drive along them; the constructor first, `MergeData` (PC only) after `LoadData`, `FindPathBeweenCross`'s local `S_pathfind` constructor after it |
| 71 | `55cf40–55d3bf` | 0x480 | `unnamed_71.cpp` (ours) | whole | no code, only header statics' initializers, the table listing the zero vector's (`55cf40`, the vector at `646ee0`) first, then those of `Dir8TableN`, `Dir8Table` and `Dir16Table` (`55cfa0`, `55d0b0`, `55d1c0`: PS2's header statics, which nothing reads) and the marker (`55cf70`, emitted second): the file that makes a precompiled header (a `stdafx.cpp` sorts here) would look so; nothing in the binary names it |
| 72 | `55d3c0–56040c` | 0x304c | `tools.cpp` | whole | PS2's file: the logo videos, `C_fire`, `C_using_object`, `C_sound_table` and `soundArena` (PS2's direction tables are file 71's on the PC) |
| 73 | `560410–5605bc` | 0x1ac | `tshift.cpp` | whole | PS2's file, after tools.cpp as on PS2 |
| 74 | `5605c0–56488c` | 0x42cc | `VE_BreakageGlass.cpp` | whole | PS2's file in PS2's order: the breaking glass (`C_Break_plain_glass`, `C_game`'s `+0x208`), `PrepareGlassSingleObject` first, `BreakGlass`, `CutMesh` and `PrepareObject` last; the mesh vectors' templates after them |
| 75 | `564890–56615c` | 0x18cc | `VE_Debris.cpp` | whole | PS2's file in PS2's order: the explosions' debris and flashes (`C_Debris`, `C_game`'s `+0x240`), `PrepareObject` last; the debris' `erase` after it |
| 76 | `566160–5661ec` | 0x8c | `WinMain.cpp` (ours) | whole | only `WinMain` (`566160`) |
| 77 | `5661f0–566f3c` | 0xd4c | `Winstuff.cpp`? | whole | the start-up's Windows helpers: the CD check (`566440`), the drive search, then the caches' `AddDir` |
| 78 | `566f40–5674ec` | 0x5ac | `C_actor_shot.cpp` | whole | PS2's file in PS2's order: constructor `566f40` (vtable `625458`) first; its `AddToCutscene` and `PlayRecord` are among C_actor.cpp's |
| 79 | `5674f0–567cec` | 0x7fc | `C_box_new.cpp` | whole | the scene's physical boxes and wheels: constructor `5674f0` (vtable `6254f0`, a `C_PhThing`) first |
| 80 | `567cf0–56ad9c` | 0x30ac | `C_bridge.cpp` | whole | PS2's file, in PS2's order: the drawbridges and the steamships they open for, constructor `567d10` (vtable `625588`); first `uzly`'s empty initializer, last the `S_BridgeCol` vector's `insert` and copy (`56aa10`, `56ad40`). Its `.bss` is in the reverse of PS2's definition order, as another file's precompiled header (`/Yu`) gives |
| 81 | `56ada0–56adcc` | 0x2c | `unnamed_81.cpp` (ours) | whole | no code, only the marker: a file that includes `<string>` and has nothing else on the PC; nothing in the binary names it (between C_bridge.cpp and c_clock.cpp, which no PS2 file sorts between) |
| 82 | `56add0–56b17c` | 0x3ac | `c_clock.cpp` | whole | `C_clock`: constructor `56add0` (vtable `625648`) first |
| 83 | `56b180–58e34c` | 0x231cc | `C_human.cpp` | whole | `C_human`, the base of `C_player` and `C_entity`: constructor `56efd0` |
| 84 | `58e350–58f15c` | 0xe0c | `C_scatter.cpp` (ours) | whole | a PC only actor (type 0x1d): constructor `58e350` (vtable `6257d0`) first, then after `AI` a static vector's initializer (`58eda0`, the vector at `647878`) and `vector<S_scatter_object>::insert(P, n, x)` (`58ee00`) |
| 85 | `58f160–5961fc` | 0x709c | `C_player.cpp` | whole | `C_player`: constructor `58f170` (vtable `625878`) |
| 86 | `596200–59641c` | 0x21c | `c_racecam.cpp` | whole | constructor `596200` (vtable `625950`) first |
| 87 | `596420–5983dc` | 0x1fbc | `C_rail_generator.cpp` | whole | the trams and trains, their tracks and passengers, in PS2's order: the four static vectors' initializers (`actor_persons`, `rail_tracks`, `actor_tram`, `actor_metro`) first, constructor `596620` (vtable `6259e8`) |
| 88 | `5983e0–5a075c` | 0x837c | `C_recorder.cpp` (ours) | whole | the in-engine cutscenes (PC only; `C_recorder` in `LoadTCK`'s messages), then the seagulls (`C_seagull`, PC only) |
| 89 | `5a0760–5bcc0c` | 0x1c4ac | `game.cpp`? | whole | `C_game` |
| 90 | `5bcc10–5bcdfc` | 0x1ec | `Load_progress.cpp`? | whole | only `cbLoadScene` (`5bcc10`), a mission's loading screen |
| 91 | `5bce00–5c25ac` | 0x57ac | `Main.cpp` | whole | PS2's file: the globals' initializers, `main` and `InitSystem` (`5bf5a0`) |
| 92 | `5c25b0–5c283c` | 0x28c | `C_cutscene_records.cpp` (ours) | whole | an actor's cutscene records (PC only) |
| 93 | `5c2840–5c503c` | 0x27fc | `g_c_glob.cpp` | whole | the first of PS2's five collision files, which are files 93 to 97 in PS2's order: `gifCollision`'s initializer first, `LoadCollision` |
| 94 | `5c5040–5c9e6c` | 0x4e2c | `g_c_line.cpp` | whole | `g_collision`'s line tests |
| 95 | `5c9e70–5cafac` | 0x113c | `g_c_linebs.cpp` | whole | PS2's file: the volumes near a place (`LocalityInNonface` first), a frame's volumes, the moving objects a line hits (PS2's `_TestLineS` and `LineInS*` dropped) |
| 96 | `5cafb0–5d58fc` | 0xa94c | `g_c_sph.cpp` | whole | PS2's file: `g_collision`'s sphere tests in PS2's order, `SphereInDynamics` first (PS2's `SphereInAACapsule` missing, the PC's sliding test after `_TestSphereB`) |
| 97 | `5d5900–5d6e4c` | 0x154c | `g_colls.cpp` | whole | the tests' wrappers: PS2's g_colls.cpp has exactly this range's functions |
| 98 | `5d6e50–5d6f7c` | 0x12c | `g_lines.cpp` (ours) | whole | the lines drawn over each frame (PC only) |
| 99 | `5d6f80–5d767c` | 0x6fc | `g_shot.cpp` | whole | `C_ShotSkeleton`, the bones the shots test against: PS2's g_shot.cpp has its `Init` and `TestCollision` and nothing else. After g_lines.cpp as the names sort, the end of a run (g_m_carc.cpp starts the next) |
| 100 | `5d7680–5d87dc` | 0x115c | `g_m_carc.cpp` | whole | `GM_Carcyclopedia`, the car encyclopedia |
| 101 | `5d87e0–5dd65c` | 0x4e7c | `g_m_comps.cpp` | whole | the menus' components: the factories of 29 classes first |
| 102 | `5dd660–5dfdac` | 0x274c | `g_m_comps2.cpp`? | whole | more components (the combo box, the list box, the scroll bar, the text input) |
| 103 | `5dfdb0–5e063c` | 0x88c | `g_m_compsm.cpp`? | whole | the PC's grid component |
| 104 | `5e0640–5e48ec` | 0x42ac | `g_m_func.cpp` | whole | the game's menus, from the main menu's quit question (`5e0640`) |
| 105 | `5e48f0–5e491c` | 0x2c | `g_m_psx.cpp`? | whole | no code, only the marker: PS2's g_m_psx.cpp (the PlayStation's memory card and controller menus, compiled out of the PC's build) or g_m_garage.cpp, the two PS2 files that sort between g_m_func.cpp and g_m_race.cpp; the code doesn't settle which. g_m_psx.cpp is likelier: PS2 lists it among its files, where g_m_garage.cpp is one of those it adds at the end of its list, with the garage menus the PC has in g_m_func.cpp |
| 106 | `5e4920–5e84bc` | 0x3b9c | `g_m_race.cpp` | whole | the racing menus, PS2's g_m_race.cpp in PS2's order (its first function is `GM_Racing::OnClick` too), and the PC's own `GM_SelectChampCarManufacturer` ("selectchampcarmanufacturer"); the classes in g_m_race.h |
| 107 | `5e84c0–5e8d0c` | 0x84c | `g_m_start.cpp` | whole | the profiles' menu, `GM_ProfileSelect` |
| 108 | `5e8d10–5ece6c` | 0x415c | `g_menu.cpp` | whole | `GM_Menu`: `menuScreenScale`'s initializer first |
| 109 | `5ece70–5f4b5c` | 0x7cec | `g_camera.cpp` | whole | `G_Camera` |
| 110 | `5f4b60–5f6a1c` | 0x1ebc | `g_dabing.cpp`? | whole | the dubbing |
| 111 | `5f6a20–604e5c` | 0xe43c | `g_indicators.cpp` | whole | `G_IndicatorsClass`, the HUD |
| 112 | `604e60–60f5bc` | 0xa75c | `g_loadsave.cpp` | whole | `G_LoadSaveClass`, with the inventory and the garage, which PS2 has in g_inventory.cpp and g_garage.cpp |
| 113 | `60f5c0–60f82c` | 0x26c | `g_material.cpp` | whole | the tables `predmety.def`, `materials.def`, `particles.def` and `voices.def` |
| 114 | `60f830–60f89c` | 0x6c | `unnamed_114.cpp` (ours) | whole | a global object of 0x2508 bytes at `6d4c30` (constructor `60f850` stores 0 at `+0x2500` and 25 at `+0x2504`), which nothing else references, and the marker; PS2 has no such object |
| 115 | `60f8a0–60f9fc` | 0x15c | `unnamed_115.cpp` (ours) | whole | a global object at `6d7138` (constructor `60f8c0`, `Init` `60f8f0`: 64 entries of 0x34 bytes, 18 of them given random places), which nothing else references, and the marker; PS2 has no such object |
| 116 | `60fa00–60fc2c` | 0x22c | `g_textdb.cpp` | whole | `G_TextDatabase` |

## Open questions

- **Unnamed ranges.** The second file without a marker, and the names of the files of the ranges that hold nothing
  (29, 49, 58, 59, 62 to 66, 81, 105: only the marker) or a global object nothing reads (71, 114, 115); no PS2 file
  name settles them but 34's and, between two, 105's. PS2's files not placed here are its own (MemoryCard.cpp,
  g_m_psx.cpp, g_vid.cpp) or have their code in other files on the PC (g_inventory.cpp and g_garage.cpp in
  g_loadsave.cpp, g_m_garage.cpp in g_m_func.cpp), besides C_ParticleManager.cpp (25's place), _m_cache_ex.cpp and
  g_c_convex.cpp: of the empty ranges only 49 (where the `g_` names sort), 58, 59 and 105 have such a name to take.
- **`.bss` under `/Yu`.** The uninitialized globals of `g_indicators.cpp` and of the menu components' factories
  (files 101 and 102) lie in the reverse of their definition order. That is what another file's precompiled header
  (`/Yu`) gives, where ours are compiled with `/YX` and laid out by VC6's hash. Which file's header they used, and
  through which include, isn't known.
