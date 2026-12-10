cmake_minimum_required(VERSION 3.25)

project(game)

# The game. The original has 118 C++ objects of its own (the Rich header's Utc12_2_CPP 9044); 116 of them end with the
# initializer of std::ctype<unsigned short>::id, which every file that includes <string> gets, and those mark the files
# in the code (docs/game-files.md). The sources in the original's order, across the folders; every file is written.
# The folders are ours, as no binary records the original's paths: actors/ (C_actor, the actors' animations and blood,
# the humans, the animals and the objects), vehicles/ (the cars, their physics and effects, the plane, the rail
# vehicles and their turnouts), ai/ (the walking paths' and the roads' webs, the police, the chases, the AI's humans,
# the pedestrians), collision/, input/ (the controls and the force feedback), mission/ (the mission and what it holds:
# the game, the scripts, the effects, rmorf.bin, the city's base blocks, the cutscenes), camera/ (the game's camera, the
# race cameras), ui/ (the menus, the HUD, the saved games and the console); at the top the start (WinMain, main,
# Winstuff), the chunks, the caches and the tools.
add_executable(game WIN32
    __mem_dbg__.cpp
    mission/m_cache.cpp
    actors/C_actor.cpp
    vehicles/C_airplane.cpp
    actors/C_animations.cpp
    C_chunk.cpp
    actors/C_blood.cpp
    actors/C_bottle.cpp
    actors/C_dyn_object.cpp
    vehicles/C_car.cpp
    vehicles/C_car_ex.cpp
    actors/C_cartridge.cpp
    actors/C_crash_obj.cpp
    actors/C_detector.cpp
    actors/C_dog.cpp
    actors/C_door.cpp
    ai/C_driver.cpp
    actors/C_drop_in_weapon.cpp
    actors/C_DropOut.cpp
    input/C_ff_manager.cpp
    actors/C_grenade.cpp
    actors/C_irenka.cpp
    actors/C_movement.cpp
    mission/C_Particle.cpp
    mission/C_ParticleEmitter.cpp
    mission/C_effects.cpp
    mission/C_ParticleType.cpp
    ai/C_person_traffic.cpp
    actors/C_PhThings.cpp
    actors/unnamed_29.cpp
    mission/C_program.cpp
    actors/C_public_physics.cpp
    actors/C_pumper.cpp
    ui/C_racing_optimal_path.cpp
    vehicles/C_rail_traffic.cpp
    vehicles/C_railway.cpp
    mission/C_rmorf.cpp
    ai/C_shvestky.cpp
    ai/C_sledovacka.cpp
    actors/C_smoke_trail.cpp
    vehicles/C_trf_c.cpp
    vehicles/C_turnout.cpp
    vehicles/C_Vehicle.cpp
    vehicles/C_Vehicle_effects.cpp
    vehicles/C_Vehicle_kernel.cpp
    vehicles/C_Vehicle_sounds.cpp
    input/controls.cpp
    vehicles/C_wagon.cpp
    ui/console.cpp
    ui/unnamed_49.cpp
    ai/jp_ai_actor_history.cpp
    ai/jp_ai_checkbuild.cpp
    ai/jp_ai_checkpoints.cpp
    ai/jp_ai_entity.cpp
    ai/jp_ai_groups.cpp
    ai/jp_ai_main.cpp
    ai/jp_ai_prislusnici.cpp
    ai/jp_ai_segments.cpp
    mission/unnamed_58.cpp
    mission/unnamed_59.cpp
    mission/Mission.cpp
    ui/multiloop.cpp
    ui/unnamed_62.cpp
    ui/unnamed_63.cpp
    ui/unnamed_64.cpp
    ui/unnamed_65.cpp
    ui/unnamed_66.cpp
    ai/pathweb.cpp
    ui/racing.cpp
    RamCompress.cpp
    ai/road_web.cpp
    unnamed_71.cpp
    tools.cpp
    mission/tshift.cpp
    vehicles/VE_BreakageGlass.cpp
    vehicles/VE_Debris.cpp
    WinMain.cpp
    Winstuff.cpp
    actors/C_actor_shot.cpp
    actors/C_box_new.cpp
    actors/C_bridge.cpp
    actors/unnamed_81.cpp
    actors/c_clock.cpp
    actors/C_human.cpp
    actors/C_scatter.cpp
    actors/C_player.cpp
    camera/c_racecam.cpp
    vehicles/C_rail_generator.cpp
    mission/C_recorder.cpp
    mission/game.cpp
    ui/Load_progress.cpp
    Main.cpp
    mission/C_cutscene_records.cpp
    collision/g_c_glob.cpp
    collision/g_c_line.cpp
    collision/g_c_linebs.cpp
    collision/g_c_sph.cpp
    collision/g_colls.cpp
    g_lines.cpp
    actors/g_shot.cpp
    ui/g_m_carc.cpp
    ui/g_m_comps.cpp
    ui/g_m_comps2.cpp
    ui/g_m_compsm.cpp
    ui/g_m_func.cpp
    ui/g_m_psx.cpp
    ui/g_m_race.cpp
    ui/g_m_start.cpp
    ui/g_menu.cpp
    camera/g_camera.cpp
    ui/g_dabing.cpp
    ui/g_indicators.cpp
    ui/g_loadsave.cpp
    g_material.cpp
    ui/unnamed_114.cpp
    ui/unnamed_115.cpp
    ui/g_textdb.cpp
    res/game.rc
)
# The resources and the version information name the executable
set_target_properties(game PROPERTIES OUTPUT_NAME Game)
# A game file includes the game's headers by their folder (ui/g_menu.h; those at the top by name), the engine's by
# theirs (I3D/I3D.h), and IJoy's and rw_data's own
target_include_directories(game PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_SOURCE_DIR}/ls3df ${CMAKE_SOURCE_DIR}/ijoy
    ${CMAKE_SOURCE_DIR}/rw_data)
# The engine's headers include the DirectX 8.1 SDK's, which come before the compiler's own (DirectX 6's). The SDK ships
# an old basetsd.h, so newer compilers need the Windows SDK's headers first.
if (MSVC_VERSION GREATER 1500)
    target_include_directories(game PRIVATE $ENV{WindowsSdkDir}/Include/$ENV{WindowsSDKVersion}/shared)
endif()
target_include_directories(game PRIVATE ${CMAKE_SOURCE_DIR}/3rdparty/dx81sdk/include)
# rw_data.lib and IJoy.lib, which rw_data.h and ijoy.h name, are our rw_data and IJoy targets' import libraries
add_dependencies(game rw_data ijoy)
target_link_directories(game PRIVATE $<TARGET_LINKER_FILE_DIR:rw_data> $<TARGET_LINKER_FILE_DIR:ijoy>)

if (MSVC_VERSION EQUAL 1200)
    # Original compile flags (/O2 comes from cmake/vc6-flags.cmake)
    # /ML - static single-threaded CRT (LIBC.LIB): no TLS functions among the imports
    # /GX - C++ exception handling: main's EH frame and the unwind funclets after the game code
    # /Gr - __fastcall: free functions take their first two arguments in ecx and edx (InitSystem); main stays __cdecl
    #       (VC6 compiles main __cdecl under any convention), WinMain is WINAPI
    # /GB, the default: the code has lea [x+x*n] chains and no npad inside functions, which /G6 (LS3DF's) gives
    # /Ob1, /O2's default: CheckCD calls FileExists, defined right before it, out of line, where /Ob2 (LS3DF's) inlines
    # it at all six calls
    target_compile_options(game PRIVATE /ML /GX /Gr)
    # /YX - automatic precompiled headers, the default of a VC6 project, as LS3DF's (tools/autopch.py): C_effects.cpp's
    #       copies of its headers' inline functions come after the end marker of its range, as /YX defers the inline
    #       functions of the precompiled headers that never come due in a file (game/mission/C_effects.h)
    set_target_properties(game PROPERTIES CXX_COMPILER_LAUNCHER "${MAFIA_PYTHON};${CMAKE_SOURCE_DIR}/tools/autopch.py")
    # C_program.cpp used the precompiled header of the file compiled before it: the copies of its further headers' inline
    # functions (the HUD's, the racing's, the caches', the menus') lie among the math header's behind Process, which
    # only a compile that uses an existing header gives (tools/autopch.py). The creator is the codeless file linked
    # right before it, whose include lines are C_program.cpp's first ones.
    set_source_files_properties(mission/C_program.cpp PROPERTIES
        COMPILE_OPTIONS "-autopch-header-of=${CMAKE_CURRENT_SOURCE_DIR}/actors/unnamed_29.cpp"
        OBJECT_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/actors/unnamed_29.cpp")
    # The original's import directory lists KERNEL32, USER32, ADVAPI32, WINMM, LS3DF, IJoy and rw_data, in the order LINK
    # searched them. Its code has LS3DF's thunks right after the game code (0x60fc30), then libcp's objects, then IJoy's and
    # rw_data's thunks (0x6101f2), then LIBC's: so IJoy and rw_data were default libraries, asked for after libcp (which
    # <string> asks for) and before LIBC, by the first object (__mem_dbg__.cpp), through ijoy.h's and rw_data.h's
    # #pragma comment(lib).
    target_link_libraries(game PRIVATE kernel32 user32 advapi32 winmm ls3df)
    # Written functions whose callers aren't written yet, which /OPT:REF would drop; an entry goes once a written file
    # calls its function (the link line is close to cmd.exe's limit). The mission's FrmActBuff functions of an actor's
    # sound (Mission.cpp)
    # C_car.cpp's and C_Vehicle.cpp's functions that only files not written yet call (C_human's, the traffic's, the
    # racing's, the scripts', the vehicles' kernel). As link items with a leading '-', which LINK takes for options as
    # well, they go into the response file, not on cmd.exe's line
    target_link_libraries(game PRIVATE
        -INCLUDE:?SetDriver@C_car@@QAEX_N@Z
        -INCLUDE:?SetTrafficCar@C_car@@QAEX_N@Z
        -INCLUDE:?SetTransparency@C_car@@QAEXM@Z
        -INCLUDE:?SetTimeParking@C_car@@QAEXXZ
        -INCLUDE:?RefreshActivePlayer@C_car@@QAEXXZ
        -INCLUDE:?SetCutTime@C_Vehicle@@QAE_NH@Z)
    # jp_ai_entity.cpp's functions that only files not written yet call (the AI's checkpoints, its logs): as link items,
    # which go into the response file
    target_link_libraries(game PRIVATE
        -INCLUDE:?isSmellable@ai_sensors@@QAE_NPAVC_actor@@I@Z
        -INCLUDE:?GetMoralka@ai_character@@QAEMXZ
        -INCLUDE:?GetAgresivita@ai_character@@QAEMXZ
        -INCLUDE:?Hit@ai_fight_modes@@QAEXM_N@Z
        -INCLUDE:?AddHuman@ai_ghost@@QAEXPAVC_human@@IM@Z)
    # C_shvestky.cpp's functions that only files not written yet call (the AI's police actions and notice board): as
    # link items, which go into the response file
    target_link_libraries(game PRIVATE
        -INCLUDE:?SerSeMuDoCesty@C_shvestky@@QAEXPAVC_human@@@Z
        -INCLUDE:?ChceHoOpichatKazdyPoldaNaOkresku@C_shvestky@@QAE_NPAVC_human@@@Z
        -INCLUDE:?DamMuPokuritJesteVice@C_shvestky@@QAEXPAVC_human@@_N@Z
        -INCLUDE:?ZalozSpisATahniDoRiti_Haleluja@C_shvestky@@QAEXPAVC_human@@PAVC_actor@@_N@Z)
    # The animations' Init of a model (C_animations.cpp)
    target_link_options(game PRIVATE /INCLUDE:?Init@C_animations_machine_de_luxe@@QAEXPAVI3D_model@@@Z)
    target_link_options(game PRIVATE /INCLUDE:?FrmActBuff_StoreActorSound@C_mission@@QAEXPAVC_actor@@HPAVI3D_sound@@@Z
        /INCLUDE:?FrmActBuff_GetActorSound@C_mission@@QAEPAVI3D_sound@@PAVC_actor@@H@Z)
    # C_human.cpp's functions that nothing written calls yet (the AI's files, the script's commands not written yet)
    target_link_options(game PRIVATE
        /INCLUDE:?GetBlob@ai_blob_log@@QAEPAUai_blob@@I@Z
        /INCLUDE:?ThrowFromCarTruck@C_human@@QAEXUS_vector@@M@Z
        /INCLUDE:?Do_ShockStart@C_human@@QAEXH@Z
        /INCLUDE:?Do_ShockDown@C_human@@QAEXH@Z
        /INCLUDE:?Do_ShockUp@C_human@@QAEXXZ
        /INCLUDE:?Do_ShockStumble@C_human@@QAEXXZ
        /INCLUDE:?EineMeineKleineAutoInLuft@C_human@@QAEXPAVC_car@@@Z
        /INCLUDE:?Do_CornerBreath@C_human@@QAE_NW4E_corner_view@1@@Z
        /INCLUDE:?Do_CornerView@C_human@@QAE_NW4E_corner_view@1@@Z
        /INCLUDE:?Do_CornerFire@C_human@@QAE_NW4E_corner_view@1@@Z
        /INCLUDE:?Do_CornerFireAimed@C_human@@QAE_NW4E_corner_view@1@@Z
        /INCLUDE:?Force_CanWorking@C_human@@QAEXXZ
        /INCLUDE:?Turn_Turn@C_human@@QAEXXZ)
    # C_sledovacka.cpp's functions that nothing written calls yet (the AI's files)
    target_link_options(game PRIVATE /INCLUDE:?EnableChangeTables@C_sledovacka@@SIX_N@Z
        /INCLUDE:?GetVoleMode@C_sledovacka@@QAEHPAVC_car@@@Z
        /INCLUDE:?DevaaateeeZasNeznaCas@C_sledovacka@@QAEIPAVC_car@@@Z
        /INCLUDE:?AddCarEscape@C_sledovacka@@QAE_NPAVC_car@@PAVC_actor@@ABUS_vector@@_NMMM@Z
        /INCLUDE:?HoniMiHoNekdoZKanclu@C_sledovacka@@QAE_NPAVC_car@@@Z)
    # jp_ai_groups.cpp's functions that nothing written calls yet (the AI's humans, the police, the traffic), with
    # ai_group::canCast, which only UnderAttack calls
    target_link_options(game PRIVATE /INCLUDE:?Add@ai_group@@QAEXPAVC_entity@@I@Z
        /INCLUDE:?Del@ai_group@@QAEXPAVC_entity@@@Z
        /INCLUDE:?GetSniff@ai_group@@QAEXPAVC_entity@@PAVC_actor@@@Z
        /INCLUDE:?UnderAttack@ai_group@@QAEXPAVC_entity@@PAVC_actor@@M@Z
        /INCLUDE:?NewGroup@ai_groups@@QAEIXZ
        /INCLUDE:?AddFollower@ai_follow_manager@@QAEXPAVC_actor@@0@Z
        /INCLUDE:?AddFollower@ai_follow_manager@@QAEXPAVC_actor@@0AAUS_vector@@@Z
        /INCLUDE:?CanFolloshipFollow@ai_follow_manager@@QAE_NPAVC_actor@@@Z
        /INCLUDE:?GetCarSeat@ai_follow_manager@@QAEHPAVC_actor@@0@Z
        /INCLUDE:?mustEnter@ai_follow_manager@@QAE_NPAVC_actor@@@Z
        /INCLUDE:?mustLeave@ai_follow_manager@@QAE_NPAVC_actor@@@Z)
    # C_PhThings.cpp's functions that nothing written calls yet: FindActors (CreateCrashActors, C_crash_obj.cpp) and
    # GetRVelMassJ (0x425189)
    target_link_options(game PRIVATE /INCLUDE:?FindActors@C_PhThing@@QAEXXZ
        /INCLUDE:?GetRVelMassJ@C_PhThing@@QAEXABUS_vector@@0PAU2@1PAM1@Z)
    # The collisions' TestDBox, which only a vehicle's code calls (g_colls.cpp), and with it _TestDBox and its tests
    # (g_c_glob.cpp)
    target_link_options(game PRIVATE /INCLUDE:?TestDBox@g_collision@@QAE_NABUI3D_bbox@@ABUS_matrix@@1ABUS_vector@@22II@Z)
    # game.cpp's functions that nothing written calls yet (the racing's, the scripts', the effects', the vehicles')
    target_link_options(game PRIVATE
        /INCLUDE:?SetHuman@C_game@@QAEXPAVC_actor@@@Z
        /INCLUDE:?ClearFrameFromFireHole@C_game@@QAEXPAVI3D_frame@@@Z
        /INCLUDE:?DelFramePlacement@C_game@@QAEXPAVI3D_frame@@@Z
        /INCLUDE:?AddDriverMan@C_game@@QAEXPAVI3D_model@@PAVC_car@@H_N@Z
        /INCLUDE:?DelDriverMan@C_game@@QAEXPAVI3D_model@@@Z
        /INCLUDE:?DelSemaphore@C_game@@QAEXPAVI3D_frame@@@Z
        /INCLUDE:?DelTelephones@C_game@@QAEXPAVI3D_frame@@@Z
        /INCLUDE:?ScratchAdd@C_game@@QAEXPAVC_car@@PAVI3D_frame@@IABUS_vector@@2@Z
        /INCLUDE:?ScratchRecompile@C_game@@QAEXPAVC_car@@PAVI3D_frame@@@Z
        /INCLUDE:?ScratchGetFreeIdx@C_game@@QAEHPAVC_car@@PAVI3D_frame@@ABUS_vector@@@Z
        /INCLUDE:?AddHydrant@C_game@@QAEXPAVI3D_frame@@@Z)
    # C_actor.cpp's functions that nothing written calls yet (the AI's)
    target_link_options(game PRIVATE /INCLUDE:?IsPossibleCollAll@C_actor@@QAE_NUS_vector@@0MAAU2@PAPAV1@@Z
        /INCLUDE:?AddFrameForPossibleColl@C_actor@@SIXPAVI3D_frame@@M@Z)
    # g_loadsave.cpp's functions that nothing written calls yet: the inventory's, the car database's and the replay's
    # the menus and the races call
    target_link_options(game PRIVATE
        /INCLUDE:?GetAmmoByID@G_Inventory@@QAEIIPAH@Z
        /INCLUDE:?GetCarClass@G_CarDatabase@@QAEII@Z
        /INCLUDE:?GetCarsByClass@G_CarDatabase@@QAEIIPAV?$vector@IV?$allocator@I@std@@@std@@PAVG_EnabledCars@@@Z
        /INCLUDE:?GetCarsByManufacturer@G_CarDatabase@@QAEIIPAV?$vector@IV?$allocator@I@std@@@std@@PAVG_EnabledCars@@@Z
        /INCLUDE:?GetPlayersByCivilMask@G_CarDatabase@@QAEIIPAV?$vector@PADV?$allocator@PAD@std@@@std@@@Z
        /INCLUDE:?GetShadowByModel@G_CarDatabase@@QAEPBDPBD@Z
        /INCLUDE:?GetWreckageByModel@G_CarDatabase@@QAEPBDPBD@Z
        /INCLUDE:?HaveItems@G_Inventory@@QAEIPAV?$vector@US_GameItem@@V?$allocator@US_GameItem@@@std@@@std@@I@Z
        /INCLUDE:?IsEnabledForChampionship@G_CarDatabase@@QAE_NII@Z
        /INCLUDE:?IsEnabledForFreeride@G_CarDatabase@@QAE_NII@Z
        /INCLUDE:?IsEnabledForRace@G_CarDatabase@@QAE_NII@Z
        /INCLUDE:?RaceCarsAddWin@G_LoadSaveClass@@QAEXI@Z
        /INCLUDE:?ReplayLoad@G_LoadSaveClass@@QAE_NI@Z
        /INCLUDE:?ReplaySet@G_LoadSaveClass@@QAEX_N0@Z
        /INCLUDE:?ReplayTick@G_LoadSaveClass@@QAEXAAH@Z)
    # g_camera.cpp's functions that nothing written calls yet: the racing's (racing.cpp) and the AI's (jp_ai_entity.cpp)
    target_link_options(game PRIVATE
        /INCLUDE:?CumNaNe@G_Camera@@QAEXPAVC_human@@0@Z
        /INCLUDE:?InitRaceCameras@G_Camera@@QAEXXZ)
    # The collisions' TestSphereSlide, which only C_dyn_object::AI calls (g_colls.cpp)
    target_link_options(game PRIVATE /INCLUDE:?TestSphereSlide@g_collision@@QAEHABUS_vector@@0MPAPAUS_slide_contact@@PAI@Z)
    # The collisions' FindDynamicCollsInLine, which only the AI's entities call (g_c_linebs.cpp)
    target_link_options(game PRIVATE
        /INCLUDE:?FindDynamicCollsInLine@g_collision@@QAEIABUS_vector@@0AAV?$vector@PAUg_collision_header@@V?$allocator@PAUg_collision_header@@@std@@@std@@I@Z)
    # The collisions' TestCurveCurve, which only C_racing calls (g_c_sph.cpp)
    target_link_options(game PRIVATE
        /INCLUDE:?TestCurveCurve@g_collision@@QAEMPBV?$vector@Ugcol_CurveSphereStruct@g_collision@@V?$allocator@Ugcol_CurveSphereStruct@g_collision@@@std@@@std@@M0M@Z)
    # g_indicators.cpp's functions that nothing written calls yet: the refuelling bar, the radar's objects and the races'
    # setters (the scripts', the racing's)
    target_link_options(game PRIVATE
        /INCLUDE:?RefullingIndicatorSetValue@G_IndicatorsClass@@QAEXM@Z
        /INCLUDE:?RadarAddObject@G_IndicatorsClass@@QAEXPAUtDynamicCollObject@@I@Z
        /INCLUDE:?RadarRemoveObject@G_IndicatorsClass@@QAEXPAUtDynamicCollObject@@@Z
        /INCLUDE:?RaceSetTime@G_IndicatorsClass@@QAEXI@Z
        /INCLUDE:?RaceSetLapTime@G_IndicatorsClass@@QAEXI@Z
        /INCLUDE:?RaceSetBestTime@G_IndicatorsClass@@QAEXI@Z
        /INCLUDE:?RaceSetPosition@G_IndicatorsClass@@QAEXII@Z
        /INCLUDE:?RaceSetLaps@G_IndicatorsClass@@QAEXII@Z
        /INCLUDE:?RaceFlashText@G_IndicatorsClass@@QAEXPBDM@Z)
    # The sound arena's GetSounds, which the entities' AI calls (tools.cpp)
    target_link_options(game PRIVATE /INCLUDE:?GetSounds@soundArena@@QAEXPAVC_entity@@@Z)
    # The force feedback's SetCondition and IsWheel, which only the cars call (C_ff_manager.cpp)
    target_link_options(game PRIVATE /INCLUDE:?SetCondition@C_ff_manager@@QAEXHPBUS_condition@@0@Z
        /INCLUDE:?IsWheel@C_ff_manager@@QAE_NH@Z)
    # pathweb.cpp's functions that nothing written calls yet (the AI's wayfinding, the wagons, the racing)
    target_link_options(game PRIVATE /INCLUDE:?FindNodeID@C_web_path@@QAEHG@Z
        /INCLUDE:?FindPath@C_web_path@@QAE_NIIPAV?$vector@IV?$allocator@I@std@@@std@@G@Z
        /INCLUDE:?FindPathCompFunc@C_web_path@@QAE_NIIPAV?$vector@IV?$allocator@I@std@@@std@@P6IMGGE@ZG@Z
        /INCLUDE:?FindPathCompFunc@C_web_path@@QAE_NIP6IHG@ZPAV?$vector@IV?$allocator@I@std@@@std@@P6IMGGE@ZG@Z
        /INCLUDE:?FindPathCompFuncJIPO@C_web_path@@QAE_NIP6IHG@ZPAV?$vector@IV?$allocator@I@std@@@std@@P6IMGGE@ZG@Z)
    # C_trf_c.cpp's function whose caller isn't written yet: NoTakMiTedaDajTuPleckuJaJuOdvezu (0x539041,
    # jp_ai_prislusnici.cpp)
    target_link_options(game PRIVATE /INCLUDE:?NoTakMiTedaDajTuPleckuJaJuOdvezu@C_traffic_car@@SI_NPAVC_car@@@Z)
    # C_person_traffic.cpp's functions whose callers aren't written yet: the rail vehicles' NewPanic of a frame and
    # RailwayInStation
    target_link_options(game PRIVATE
        /INCLUDE:?NewPanic@C_traffic_generator@@SIXPAVI3D_frame@@@Z
        /INCLUDE:?RailwayInStation@C_traffic_generator@@SIXPAVC_railway@@AAV?$vector@Urentry@@V?$allocator@Urentry@@@std@@@std@@@Z)
    # racing.cpp's functions that only the racing menus (range 106, not written yet) and ExecuteRacingMenu call
    target_link_options(game PRIVATE
        /INCLUDE:?FinalPositionsSet@C_champ_circuit@@QAEXXZ
        /INCLUDE:?GetRacePoints@C_opponent@@QAEIXZ
        /INCLUDE:?LoadCircuits@C_racing@@QAE_NXZ
        /INCLUDE:?LoadChamps@C_racing@@QAE_NXZ
        /INCLUDE:?SetCurrentChamp@C_racing@@QAEXPAVC_championship@@@Z
        /INCLUDE:?SetCurrentChampCircuit@C_racing@@QAEXPAVC_champ_circuit@@@Z
        /INCLUDE:?AddOpponents@C_racing@@QAEXPAII@Z
        /INCLUDE:?AddOpponent@C_racing@@QAEXII@Z
        /INCLUDE:?GenerateOpponents@C_racing@@QAEXI@Z
        /INCLUDE:?FillOpponentNameModel@C_racing@@QAEIPAVC_opponent@@I@Z
        /INCLUDE:?LoadChampsProfile@C_racing@@QAE_NXZ
        /INCLUDE:?LoadBestTimes@C_racing@@QAE_NXZ
        /INCLUDE:?CanRunRace@C_racing@@QAE_NXZ
        /INCLUDE:?EndRace@C_racing@@QAE_NXZ
        /INCLUDE:?GenerateQualification@C_racing@@QAEXXZ
        /INCLUDE:?GetDifficulty2@C_racing@@QAEMXZ
        /INCLUDE:?StartTimer@C_racing@@QAEXXZ
        /INCLUDE:?AddElapsedTime@C_racing@@QAEXXZ
        /INCLUDE:?GMenuTogleResultsVisibility@C_racing@@QAEXXZ
        /INCLUDE:?GMenuGetResultsVisibility@C_racing@@QAE_NXZ
        /INCLUDE:?GetResults@C_championship@@QAEIPAVC_opponent@@@Z
        /INCLUDE:?GetChampionshipPos@C_championship@@QAEIPAVC_opponent@@@Z
        /INCLUDE:?GetCurrentCircuitID@C_racing@@QAEHXZ
        /INCLUDE:?GetCurrentChampID@C_racing@@QAEHXZ
        /INCLUDE:?SetDamage@C_racing@@QAEX_N@Z
        /INCLUDE:?CreatePodium@C_racing@@QAEXXZ
        /INCLUDE:?DeletePodium@C_racing@@QAEXXZ
        /INCLUDE:?FakeFinalPositions@C_racing@@QAEXXZ
        /INCLUDE:?IsLastChampCircuit@C_racing@@QAE_NXZ)
    # The rail vehicles' isInStation and isInStop, which only C_entity calls (C_railway.cpp)
    target_link_options(game PRIVATE /INCLUDE:?isInStation@C_railway@@QAE_NXZ /INCLUDE:?isInStop@C_railway@@QAE_NXZ)
    # No /DEBUG (the original has no debug directory), no relocations (an EXE's default), no checksum.
    # The original's link time (2003-06-30)
    postlink(game --timestamp 0x3f004aa7)
else()
    target_link_libraries(game PRIVATE user32 advapi32 winmm ls3df ijoy)
endif()

vc6_header_dependencies(game ${CMAKE_SOURCE_DIR}/ls3df ${CMAKE_SOURCE_DIR}/ijoy ${CMAKE_SOURCE_DIR}/rw_data)
# RC's dependency output lists only included headers, not the files the script loads, so a changed icon wouldn't
# rebuild the resources
set_property(SOURCE res/game.rc APPEND PROPERTY OBJECT_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/res/mafia.ico")
