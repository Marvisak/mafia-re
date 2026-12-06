cmake_minimum_required(VERSION 3.29)

project(mafia)

include_directories(common)

# VC6 has no /showIncludes, so Ninja can't tell which headers a source includes.
# Make every source of the target depend on all project headers instead, and on those of the other folders given.
function(vc6_header_dependencies target)
    if (MSVC_VERSION EQUAL 1200)
        set(globs "${CMAKE_CURRENT_SOURCE_DIR}/*.h" "${CMAKE_SOURCE_DIR}/common/*.h")
        foreach(dir ${ARGN})
            list(APPEND globs "${dir}/*.h")
        endforeach()
        file(GLOB_RECURSE headers CONFIGURE_DEPENDS ${globs})
        get_target_property(sources ${target} SOURCES)
        set_property(SOURCE ${sources} APPEND PROPERTY OBJECT_DEPENDS ${headers})
    endif()
endfunction()

# The byte-exact builds (vc6, vs2008) get the original's link-time metadata after the link: the timestamps and the
# CodeView record, which the linker takes from the clock and the build tree (tools/postlink.py). The vc6-pdb build
# keeps the linker's, which match its PDB.
find_program(MAFIA_PYTHON NAMES python python3 HINTS "${CMAKE_SOURCE_DIR}/.venv/Scripts" REQUIRED)
function(postlink target)
    if ((MSVC_VERSION EQUAL 1200 OR MSVC_VERSION EQUAL 1500) AND CMAKE_BUILD_TYPE STREQUAL "Release")
        add_custom_command(TARGET ${target} POST_BUILD
            COMMAND "${MAFIA_PYTHON}" "${CMAKE_SOURCE_DIR}/tools/postlink.py" "$<TARGET_FILE:${target}>" ${ARGN}
            VERBATIM)
    endif()
endfunction()

# VC6 LINK converts a target's .res through CVTRES into a temporary file whose name two links at once can share
# (CVT1108, "cannot open ...\lnk2 for writing"), so the VC6 builds link one target at a time.
if (MSVC_VERSION EQUAL 1200)
    set_property(GLOBAL APPEND PROPERTY JOB_POOLS vc6_link=1)
    set(CMAKE_JOB_POOL_LINK vc6_link)
endif()

# VC6 has no /FS: /Zi compiles of one target share its vc60.pdb, and parallel ones fail with C1033.
# Only the PDB build compiles with /Zi, so only it runs one compile at a time.
if (MSVC_VERSION EQUAL 1200 AND CMAKE_BUILD_TYPE STREQUAL "RelWithDebInfo")
    set_property(GLOBAL APPEND PROPERTY JOB_POOLS vc6_compile=1)
    set(CMAKE_JOB_POOL_COMPILE vc6_compile)
endif()

# Visual C++ 2008 builds only Steam's 2010 setup.exe
if (NOT MSVC_VERSION EQUAL 1500)
    add_subdirectory(rw_data)
    add_subdirectory(ijoy)
    add_subdirectory(ls3df)
    # Patch 1.1's LS3DF.dll, from the same sources (ls3df/CMakeLists.txt)
    set(LS3DF_1_1 ON)
    add_subdirectory(ls3df ls3df_1_1)
    unset(LS3DF_1_1)
    add_subdirectory(game)
    # 1.0's setup.exe, from the same sources (setup/CMakeLists.txt)
    set(SETUP_1_0 ON)
    add_subdirectory(setup setup_1_0)
    unset(SETUP_1_0)
    # Steam's Russian and Polish setup.exe: 1.2's code and the week older Polish code, with their own resources
    # (setup/CMakeLists.txt)
    set(SETUP_LANGUAGE russian)
    add_subdirectory(setup setup_russian)
    set(SETUP_LANGUAGE polish)
    add_subdirectory(setup setup_polish)
    # And the Czech one, August 2002's code built without optimization
    set(SETUP_LANGUAGE czech)
    add_subdirectory(setup setup_czech)
    unset(SETUP_LANGUAGE)
endif()
add_subdirectory(setup)

# reccmp reads the recompiled binaries and their PDBs from reccmp-build.yml in the build directory. Each tree's file
# also names the targets the other toolchain's tree builds (build/vs2008, build/vc6-pdb), where they are: reccmp warns
# about a project target the file lacks, and every target then compares from either tree.
if (MSVC_VERSION EQUAL 1200 AND CMAKE_BUILD_TYPE STREQUAL "RelWithDebInfo")
    file(GENERATE OUTPUT "${CMAKE_BINARY_DIR}/reccmp-build.yml" CONTENT
"project: ${CMAKE_SOURCE_DIR}
targets:
  RWDATA:
    path: $<TARGET_FILE:rw_data>
    pdb: $<TARGET_PDB_FILE:rw_data>
  SETUP:
    path: $<TARGET_FILE:setup>
    pdb: $<TARGET_PDB_FILE:setup>
  SETUP10:
    path: $<TARGET_FILE:setup_1_0>
    pdb: $<TARGET_PDB_FILE:setup_1_0>
  SETUPCZ:
    path: $<TARGET_FILE:setup_czech>
    pdb: $<TARGET_PDB_FILE:setup_czech>
  SETUPPL:
    path: $<TARGET_FILE:setup_polish>
    pdb: $<TARGET_PDB_FILE:setup_polish>
  IJOY:
    path: $<TARGET_FILE:ijoy>
    pdb: $<TARGET_PDB_FILE:ijoy>
  LS3DF:
    path: $<TARGET_FILE:ls3df>
    pdb: $<TARGET_PDB_FILE:ls3df>
  LS3DF11:
    path: $<TARGET_FILE:ls3df_1_1>
    pdb: $<TARGET_PDB_FILE:ls3df_1_1>
  GAME:
    path: $<TARGET_FILE:game>
    pdb: $<TARGET_PDB_FILE:game>
  SETUPSTEAM:
    path: ${CMAKE_SOURCE_DIR}/build/vs2008/setup/setup.exe
    pdb: ${CMAKE_SOURCE_DIR}/build/vs2008/setup/setup.pdb
")
elseif (MSVC_VERSION EQUAL 1500)
    file(GENERATE OUTPUT "${CMAKE_BINARY_DIR}/reccmp-build.yml" CONTENT
"project: ${CMAKE_SOURCE_DIR}
targets:
  SETUPSTEAM:
    path: $<TARGET_FILE:setup>
    pdb: $<TARGET_PDB_FILE:setup>
  RWDATA:
    path: ${CMAKE_SOURCE_DIR}/build/vc6-pdb/rw_data/rw_data.dll
    pdb: ${CMAKE_SOURCE_DIR}/build/vc6-pdb/rw_data/rw_data.pdb
  SETUP:
    path: ${CMAKE_SOURCE_DIR}/build/vc6-pdb/setup/setup.exe
    pdb: ${CMAKE_SOURCE_DIR}/build/vc6-pdb/setup/setup.pdb
  SETUP10:
    path: ${CMAKE_SOURCE_DIR}/build/vc6-pdb/setup_1_0/setup.exe
    pdb: ${CMAKE_SOURCE_DIR}/build/vc6-pdb/setup_1_0/setup.pdb
  SETUPCZ:
    path: ${CMAKE_SOURCE_DIR}/build/vc6-pdb/setup_czech/setup.exe
    pdb: ${CMAKE_SOURCE_DIR}/build/vc6-pdb/setup_czech/setup.pdb
  SETUPPL:
    path: ${CMAKE_SOURCE_DIR}/build/vc6-pdb/setup_polish/setup.exe
    pdb: ${CMAKE_SOURCE_DIR}/build/vc6-pdb/setup_polish/setup.pdb
  IJOY:
    path: ${CMAKE_SOURCE_DIR}/build/vc6-pdb/ijoy/IJoy.dll
    pdb: ${CMAKE_SOURCE_DIR}/build/vc6-pdb/ijoy/IJoy.pdb
  LS3DF:
    path: ${CMAKE_SOURCE_DIR}/build/vc6-pdb/ls3df/LS3DF.dll
    pdb: ${CMAKE_SOURCE_DIR}/build/vc6-pdb/ls3df/LS3DF.pdb
  LS3DF11:
    path: ${CMAKE_SOURCE_DIR}/build/vc6-pdb/ls3df_1_1/LS3DF.dll
    pdb: ${CMAKE_SOURCE_DIR}/build/vc6-pdb/ls3df_1_1/LS3DF.pdb
  GAME:
    path: ${CMAKE_SOURCE_DIR}/build/vc6-pdb/game/Game.exe
    pdb: ${CMAKE_SOURCE_DIR}/build/vc6-pdb/game/Game.pdb
")
endif()
