cmake_minimum_required(VERSION 3.29)

project(mafia)

include_directories(common)

# VC6 has no /showIncludes, so Ninja can't learn from the compiler which headers a source includes. tools/vc6deps.py,
# put first among the target's compiler launchers, writes the depfile Ninja reads for each C and C++ object from the
# include lines of its source and of the headers they name. Resource scripts get none (cmake/vc6.cmake): they depend
# on every header of the target's folder, where their includes are.
function(vc6_header_dependencies target)
    if (MSVC_VERSION EQUAL 1200)
        foreach(lang C CXX)
            get_target_property(launcher ${target} ${lang}_COMPILER_LAUNCHER)
            if (NOT launcher)
                set(launcher "")
            endif()
            list(PREPEND launcher "${MAFIA_PYTHON}" "${CMAKE_SOURCE_DIR}/tools/vc6deps.py")
            set_target_properties(${target} PROPERTIES ${lang}_COMPILER_LAUNCHER "${launcher}")
        endforeach()
        get_target_property(scripts ${target} SOURCES)
        list(FILTER scripts INCLUDE REGEX "\\.rc$")
        if (scripts)
            file(GLOB_RECURSE headers CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/*.h")
            set_property(SOURCE ${scripts} APPEND PROPERTY OBJECT_DEPENDS ${headers})
        endif()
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

# LINK sorts each DLL's import slots and the function COMDATs it folds with the qsort of the msvcrt.dll it runs on,
# which keeps equal entries in no fixed order: the import order and the copy of each folded group that survives are
# that qsort's. LS3DF's, IJoy's and the Russian and Czech setups' originals were linked with VC6's, which Windows
# 2000's msvcrt.dll has and current Windows doesn't; the other originals with the one current Windows has. So those
# targets link with a copy of their LINK.EXE that imports VC6's qsort from a shim (tools/linkq.py), made here into the
# build tree: the linker types VC6Q (SP5's LINK) and VC6RTMQ (VC6 RTM's, IJoy's).
function(vc6_qsort_linker type link)
    set(out "${CMAKE_BINARY_DIR}/linkq/${type}")
    set(tool "${CMAKE_SOURCE_DIR}/tools/linkq.py")
    if (NOT EXISTS "${out}/LINK.EXE" OR "${tool}" IS_NEWER_THAN "${out}/LINK.EXE")
        execute_process(COMMAND "${MAFIA_PYTHON}" "${tool}" "${link}" "${out}" COMMAND_ERROR_IS_FATAL ANY)
    endif()
    foreach(lang C CXX)
        set(CMAKE_${lang}_USING_LINKER_${type} "${out}/LINK.EXE" PARENT_SCOPE)
    endforeach()
endfunction()
if (MSVC_VERSION EQUAL 1200)
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/tools/linkq.py")
    vc6_qsort_linker(VC6Q "${CMAKE_LINKER}")
    vc6_qsort_linker(VC6RTMQ "${CMAKE_SOURCE_DIR}/3rdparty/msvc600/VC98/Bin/LINK.EXE")
endif()

# Which copy of a group of identical functions that qsort leaves first also depends on the functions the linker
# drops, which are in no file. Where a target's source has every function it can be shown to have had and the
# copies still differ, a table has the copies the original's linker kept (tools/foldlink.py), and the target links
# through a second copy of the VC6Q linker that applies it: fold_table(<target> <table>). MAFIA_FOLD_TABLES=OFF
# links such targets as the others.
option(MAFIA_FOLD_TABLES "Keep the folded functions' copies the originals kept, by table" ON)
function(fold_table target table)
    if (NOT MSVC_VERSION EQUAL 1200 OR NOT MAFIA_FOLD_TABLES)
        return()
    endif()
    set(out "${CMAKE_BINARY_DIR}/linkq/VC6QF")
    set(tool "${CMAKE_SOURCE_DIR}/tools/foldlink.py")
    if (NOT EXISTS "${out}/LINK.EXE" OR "${tool}" IS_NEWER_THAN "${out}/LINK.EXE"
            OR "${CMAKE_SOURCE_DIR}/tools/foldsort.c" IS_NEWER_THAN "${out}/LINK.EXE")
        execute_process(COMMAND "${MAFIA_PYTHON}" "${tool}" --make-shim "${CMAKE_BINARY_DIR}/linkq/VC6Q" "${out}"
            COMMAND_ERROR_IS_FATAL ANY)
    endif()
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${tool}" "${CMAKE_SOURCE_DIR}/tools/foldsort.c")
    set_property(TARGET ${target} PROPERTY CXX_LINKER_LAUNCHER "${MAFIA_PYTHON}" "${tool}" --shim "${out}"
        --table "${table}" --)
    set_property(TARGET ${target} APPEND PROPERTY LINK_DEPENDS "${table}")
endfunction()

# Visual C++ 2008 builds only Steam's 2010 setup.exe
if (NOT MSVC_VERSION EQUAL 1500)
    add_subdirectory(rw_data)
    add_subdirectory(ijoy)
    add_subdirectory(ls3df)
    # Patch 1.1's LS3DF.dll, from the same sources (ls3df/CMakeLists.txt)
    set(LS3DF_1_1 ON)
    add_subdirectory(ls3df ls3df_1_1)
    # And the engine V3.93.2 of 2003-01-22, 1.1's code two weeks earlier (ls3df/CMakeLists.txt)
    set(LS3DF_3_93_2 ON)
    add_subdirectory(ls3df ls3df_3_93_2)
    unset(LS3DF_3_93_2)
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
