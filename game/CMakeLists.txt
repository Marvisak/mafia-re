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
    # Append the extra object to preserve the original order of CRT initializers.
    actors/C_PhThings_hit.cpp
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
    # NDEBUG - a VC6 release configuration, as the engine's: the asserts of the headers the game shares with it
    #          (C_list's and I3D_triface's index operators, S_matrix's) compile to nothing but count for the inline
    #          budget
    target_compile_definitions(game PRIVATE NDEBUG)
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
    # C_bridge.cpp used the precompiled header of a file with the same include lines: the original's uninitialized
    # globals come in the reverse of the declaration order, as only an explicit /Yu gives (tools/autopch.py; the .bss
    # comment in game/actors/C_bridge.cpp). The source itself stands for the file that made the header before it,
    # and its first include, actors/C_bridge.h, ends the header.
    set_source_files_properties(actors/C_bridge.cpp PROPERTIES
        COMPILE_OPTIONS "-autopch-yu=actors/C_bridge.h")
    # g_indicators.cpp used the precompiled header of a file with the same include lines: the original's
    # uninitialized globals come in the reverse of the declaration order (the .bss comment in game/ui/g_indicators.cpp).
    set_source_files_properties(ui/g_indicators.cpp PROPERTIES
        COMPILE_OPTIONS "-autopch-yu=ui/g_indicators.h")
    # g_dabing.cpp used the precompiled header of a file with the same include lines (the .bss comment at its top).
    set_source_files_properties(ui/g_dabing.cpp PROPERTIES
        COMPILE_OPTIONS "-autopch-yu=ui/g_dabing.h")
    # g_camera.cpp used the precompiled header of a file with the same include lines (the .bss comment at its top).
    set_source_files_properties(camera/g_camera.cpp PROPERTIES
        COMPILE_OPTIONS "-autopch-yu=I3D/I3d_math.h")
    # The original's import directory lists KERNEL32, USER32, ADVAPI32, WINMM, LS3DF, IJoy and rw_data, in the order LINK
    # searched them. Its code has LS3DF's thunks right after the game code (0x60fc30), then libcp's objects, then IJoy's and
    # rw_data's thunks (0x6101f2), then LIBC's: so IJoy and rw_data were default libraries, asked for after libcp (which
    # <string> asks for) and before LIBC, by the first object (__mem_dbg__.cpp), through ijoy.h's and rw_data.h's
    # #pragma comment(lib).
    target_link_libraries(game PRIVATE kernel32 user32 advapi32 winmm ls3df)
    # No /DEBUG (the original has no debug directory), no relocations (an EXE's default), no checksum.
    # The original's link time (2003-06-30)
    postlink(game --timestamp 0x3f004aa7)
else()
    target_link_libraries(game PRIVATE user32 advapi32 winmm ls3df ijoy)
endif()

vc6_header_dependencies(game)
# The resource script depends on headers only (vc6_header_dependencies), not on the files it loads, so a changed icon
# wouldn't rebuild the resources
set_property(SOURCE res/game.rc APPEND PROPERTY OBJECT_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/res/mafia.ico")
